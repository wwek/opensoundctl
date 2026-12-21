#!/usr/bin/env python3
# OpenSoundCtl - open source Bluetooth audio peripheral control.
# Copyright (C) 2026 OpenSoundCtl contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""TCP <-> Classic Bluetooth SPP reference bridge.

iOS has no public Classic Bluetooth SPP/RFCOMM API. This bridge gives an iOS
client a plain TCP byte-stream connection to a soundbar that speaks SPP.

Wire format (both directions, big-endian):
    +--------------------+--------------------------+
    | uint32 length (BE) | payload bytes (length)   |
    +--------------------+--------------------------+
A zero-length frame is a heartbeat and carries no payload. GAIA payloads are
opaque to the bridge; bytes are forwarded unchanged.

Only the Python standard library is used. Linux and Android/Termux expose
AF_BLUETOOTH RFCOMM sockets; on other systems use --spp-device with an
already-bound serial/RFCOMM device such as /dev/rfcomm0.
"""

from __future__ import annotations

import argparse
import asyncio
import os
import signal
import socket
import struct
import sys
import termios
import threading
import tty
from typing import Callable, List, Optional

MAX_FRAME_BYTES = 4096
FRAME_HEADER = struct.Struct(">I")


class FrameError(ValueError):
    """Raised when the incoming TCP stream violates the frame format."""


def encode_frame(payload: bytes) -> bytes:
    if len(payload) > MAX_FRAME_BYTES:
        raise ValueError(f"payload exceeds {MAX_FRAME_BYTES} bytes")
    return FRAME_HEADER.pack(len(payload)) + payload


class FrameDecoder:
    """Incremental decoder for the length-prefixed frame protocol."""

    def __init__(self, max_frame: int = MAX_FRAME_BYTES) -> None:
        self._buffer = bytearray()
        self._max_frame = max_frame

    def feed(self, data: bytes) -> List[bytes]:
        """Append bytes and return complete non-empty payloads.

        Zero-length frames are heartbeats and are consumed silently. Raises
        FrameError when a declared length exceeds the configured limit; the
        caller should close the connection.
        """
        if data:
            self._buffer.extend(data)
        payloads: List[bytes] = []
        while len(self._buffer) >= FRAME_HEADER.size:
            length = FRAME_HEADER.unpack_from(self._buffer, 0)[0]
            if length > self._max_frame:
                self._buffer.clear()
                raise FrameError(
                    f"frame length {length} exceeds maximum {self._max_frame}"
                )
            total = FRAME_HEADER.size + length
            if len(self._buffer) < total:
                break
            payload = bytes(self._buffer[FRAME_HEADER.size:total])
            del self._buffer[:total]
            if length == 0:
                continue
            payloads.append(payload)
        return payloads

    @property
    def pending_bytes(self) -> int:
        return len(self._buffer)


class SppLink:
    """Blocking byte-stream link to the soundbar (SPP socket or serial TTY)."""

    def read_some(self, size: int) -> bytes:  # pragma: no cover - interface
        raise NotImplementedError

    def write_all(self, data: bytes) -> None:  # pragma: no cover - interface
        raise NotImplementedError

    def close(self) -> None:  # pragma: no cover - interface
        raise NotImplementedError


class SocketSppLink(SppLink):
    def __init__(self, sock: socket.socket) -> None:
        self._sock = sock

    def read_some(self, size: int) -> bytes:
        return self._sock.recv(size)

    def write_all(self, data: bytes) -> None:
        self._sock.sendall(data)

    def close(self) -> None:
        try:
            self._sock.close()
        except OSError:
            pass


class TtySppLink(SppLink):
    def __init__(self, path: str) -> None:
        self._fd = os_open_raw(path)

    def read_some(self, size: int) -> bytes:
        return os.read(self._fd, size)

    def write_all(self, data: bytes) -> None:
        view = memoryview(data)
        while view:
            written = os.write(self._fd, view)
            if written <= 0:
                raise OSError("short write to SPP device")
            view = view[written:]

    def close(self) -> None:
        try:
            os.close(self._fd)
        except OSError:
            pass


def os_open_raw(path: str) -> int:
    fd = os.open(path, os.O_RDWR | os.O_NOCTTY)
    try:
        tty.setraw(fd)
        attrs = termios.tcgetattr(fd)
        attrs[3] &= ~(termios.ECHO | termios.ICANON | termios.ISIG)
        termios.tcsetattr(fd, termios.TCSANOW, attrs)
    except termios.error:
        pass
    return fd


def open_rfcomm(address: str, channel: int) -> SppLink:
    if not hasattr(socket, "AF_BLUETOOTH") or not hasattr(socket, "BTPROTO_RFCOMM"):
        raise OSError(
            "this Python build has no AF_BLUETOOTH/BTPROTO_RFCOMM; "
            "use --spp-device /dev/rfcomm0 instead"
        )
    sock = socket.socket(socket.AF_BLUETOOTH, socket.SOCK_STREAM, socket.BTPROTO_RFCOMM)
    try:
        sock.connect((address, channel))
    except OSError:
        sock.close()
        raise
    return SocketSppLink(sock)


class Bridge:
    """Single-client TCP server that relays framed bytes to one SPP link.

    One client is served at a time. Frames from that client are forwarded to
    SPP strictly in order (multiple commands are processed serially). Bytes
    read from SPP are framed and sent back to the active client; data arriving
    while no client is connected is dropped.
    """

    def __init__(
        self,
        spp: SppLink,
        host: str = "0.0.0.0",
        port: int = 8765,
        heartbeat: float = 10.0,
        max_frame: int = MAX_FRAME_BYTES,
        log: Optional[Callable[[str], None]] = None,
    ) -> None:
        self.spp = spp
        self.host = host
        self.port = port
        self.heartbeat = heartbeat
        self.max_frame = max_frame
        self._log = log or (lambda message: print(message, file=sys.stderr, flush=True))
        self._server: Optional[asyncio.AbstractServer] = None
        self._loop: Optional[asyncio.AbstractEventLoop] = None
        self._stop_event: Optional[asyncio.Event] = None
        self._spp_write_lock: Optional[asyncio.Lock] = None
        self._active_writer: Optional[asyncio.StreamWriter] = None
        self._active_queue: Optional["asyncio.Queue[Optional[bytes]]"] = None
        self._reader_thread: Optional[threading.Thread] = None
        self._closing = False
        self._spp_failed: Optional[str] = None

    @property
    def actual_port(self) -> int:
        if self._server is None or not self._server.sockets:
            return self.port
        return int(self._server.sockets[0].getsockname()[1])

    async def start(self) -> int:
        self._loop = asyncio.get_running_loop()
        self._stop_event = asyncio.Event()
        self._spp_write_lock = asyncio.Lock()
        self._server = await asyncio.start_server(
            self._handle_client, self.host, self.port, reuse_address=True
        )
        self._reader_thread = threading.Thread(
            target=self._spp_reader, name="spp-reader", daemon=True
        )
        self._reader_thread.start()
        return self.actual_port

    async def wait_closed(self) -> None:
        assert self._stop_event is not None
        await self._stop_event.wait()

    async def close(self) -> None:
        self._closing = True
        if self._stop_event is not None:
            self._stop_event.set()
        if self._active_queue is not None:
            try:
                self._active_queue.put_nowait(None)
            except RuntimeError:
                pass
        if self._server is not None:
            self._server.close()
            await self._server.wait_closed()
            self._server = None
        self.spp.close()

    def request_stop(self) -> None:
        self._closing = True
        if self._loop is not None and self._stop_event is not None:
            self._loop.call_soon_threadsafe(self._stop_event.set)

    def _spp_reader(self) -> None:
        while not self._closing:
            try:
                chunk = self.spp.read_some(1024)
            except OSError as error:
                if self._closing:
                    return
                self._spp_failed = f"SPP read failed: {error}"
                self._call_stop()
                return
            if not chunk:
                if not self._closing:
                    self._spp_failed = "SPP link closed by peer"
                    self._call_stop()
                return
            loop = self._loop
            if loop is None or loop.is_closed():
                return
            loop.call_soon_threadsafe(self._deliver_from_spp, chunk)

    def _call_stop(self) -> None:
        loop = self._loop
        if loop is not None and not loop.is_closed():
            loop.call_soon_threadsafe(self.request_stop)

    def _deliver_from_spp(self, chunk: bytes) -> None:
        if self._active_queue is not None and not self._closing:
            self._active_queue.put_nowait(chunk)
        else:
            self._log(f"drop {len(chunk)} SPP byte(s): no active TCP client")

    async def _handle_client(
        self, reader: asyncio.StreamReader, writer: asyncio.StreamWriter
    ) -> None:
        if self._active_writer is not None:
            self._log("rejecting extra TCP client: one client is already active")
            writer.close()
            try:
                await writer.wait_closed()
            except OSError:
                pass
            return

        self._active_writer = writer
        queue: "asyncio.Queue[Optional[bytes]]" = asyncio.Queue()
        self._active_queue = queue
        peer = writer.get_extra_info("peername")
        self._log(f"client connected: {peer}")
        decoder = FrameDecoder(max_frame=self.max_frame)
        outbound_task = asyncio.create_task(self._pump_to_client(writer, queue))
        try:
            while True:
                data = await reader.read(1024)
                if not data:
                    break
                try:
                    payloads = decoder.feed(data)
                except FrameError as error:
                    self._log(f"protocol error: {error}")
                    break
                for payload in payloads:
                    assert self._spp_write_lock is not None
                    async with self._spp_write_lock:
                        try:
                            await asyncio.to_thread(self.spp.write_all, payload)
                        except OSError as error:
                            self._spp_failed = f"SPP write failed: {error}"
                            self.request_stop()
                            return
        except (ConnectionResetError, asyncio.IncompleteReadError):
            pass
        finally:
            queue.put_nowait(None)
            outbound_task.cancel()
            try:
                await outbound_task
            except (asyncio.CancelledError, Exception):
                pass
            self._active_writer = None
            self._active_queue = None
            writer.close()
            try:
                await writer.wait_closed()
            except (OSError, ConnectionResetError):
                pass
            self._log("client disconnected")

    async def _pump_to_client(
        self,
        writer: asyncio.StreamWriter,
        queue: "asyncio.Queue[Optional[bytes]]",
    ) -> None:
        try:
            while True:
                if self.heartbeat > 0:
                    try:
                        item = await asyncio.wait_for(queue.get(), timeout=self.heartbeat)
                    except asyncio.TimeoutError:
                        writer.write(encode_frame(b""))
                        await writer.drain()
                        continue
                else:
                    item = await queue.get()
                if item is None:
                    return
                for offset in range(0, len(item), self.max_frame):
                    writer.write(encode_frame(item[offset:offset + self.max_frame]))
                await writer.drain()
        except (ConnectionResetError, BrokenPipeError, asyncio.CancelledError):
            return


def build_arg_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        description="Relay framed TCP bytes to a Classic Bluetooth SPP soundbar."
    )
    parser.add_argument("--listen-host", default="0.0.0.0", help="TCP bind address (default 0.0.0.0)")
    parser.add_argument("--listen-port", type=int, default=8765, help="TCP listen port (default 8765)")
    parser.add_argument("--spp-address", help="Bluetooth MAC address of the soundbar")
    parser.add_argument("--spp-channel", type=int, default=1, help="RFCOMM channel (default 1)")
    parser.add_argument("--spp-device", help="bound RFCOMM/serial device path, e.g. /dev/rfcomm0")
    parser.add_argument(
        "--spp-echo",
        action="store_true",
        help="loopback smoke-test mode; does not talk to a real soundbar",
    )
    parser.add_argument(
        "--heartbeat",
        type=float,
        default=10.0,
        help="send an empty heartbeat frame after this many idle seconds (0 disables)",
    )
    parser.add_argument(
        "--max-frame",
        type=int,
        default=MAX_FRAME_BYTES,
        help=f"maximum accepted payload bytes (default {MAX_FRAME_BYTES})",
    )
    parser.add_argument("--verbose", action="store_true")
    return parser


def open_spp_from_args(args: argparse.Namespace) -> SppLink:
    if args.spp_echo:
        return open_echo_link()
    if args.spp_address:
        return open_rfcomm(args.spp_address, args.spp_channel)
    if args.spp_device:
        return TtySppLink(args.spp_device)
    raise SystemExit("one of --spp-address, --spp-device or --spp-echo is required")


def open_echo_link() -> SppLink:
    """Loopback SPP link for smoke testing the TCP framing without hardware."""
    ours, echo = socket.socketpair()
    def echo_loop() -> None:
        try:
            while True:
                data = echo.recv(1024)
                if not data:
                    return
                echo.sendall(data)
        except OSError:
            return
    threading.Thread(target=echo_loop, name="spp-echo", daemon=True).start()
    return SocketSppLink(ours)


async def run_cli(args: argparse.Namespace) -> int:
    try:
        spp = open_spp_from_args(args)
    except OSError as error:
        print(f"spp_tcp_bridge: cannot open SPP link: {error}", file=sys.stderr)
        return 1
    log = lambda m: print(m, file=sys.stderr, flush=True)
    bridge = Bridge(
        spp=spp,
        host=args.listen_host,
        port=args.listen_port,
        heartbeat=args.heartbeat,
        max_frame=args.max_frame,
        log=log,
    )
    port = await bridge.start()
    print(f"spp_tcp_bridge: listening on {args.listen_host}:{port}", file=sys.stderr, flush=True)
    loop = asyncio.get_running_loop()
    for signame in ("SIGINT", "SIGTERM"):
        sig = getattr(signal, signame, None)
        if sig is not None:
            try:
                loop.add_signal_handler(sig, bridge.request_stop)
            except NotImplementedError:
                pass
    await bridge.wait_closed()
    await bridge.close()
    if bridge._spp_failed:
        print(f"spp_tcp_bridge: {bridge._spp_failed}", file=sys.stderr)
        return 1
    return 0


def main(argv: Optional[List[str]] = None) -> int:
    args = build_arg_parser().parse_args(argv)
    try:
        return asyncio.run(run_cli(args))
    except KeyboardInterrupt:
        return 0


if __name__ == "__main__":
    raise SystemExit(main())
