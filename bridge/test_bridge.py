#!/usr/bin/env python3
# OpenSoundCtl - open source Bluetooth audio peripheral control.
# Copyright (C) 2026 OpenSoundCtl contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Stdlib-only tests for the TCP <-> SPP reference bridge."""

from __future__ import annotations

import asyncio
import socket
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from spp_tcp_bridge import (  # noqa: E402
    Bridge,
    FrameDecoder,
    FrameError,
    SocketSppLink,
    encode_frame,
)


class FrameCodecTests(unittest.TestCase):
    def test_encode_is_big_endian_length_prefix(self) -> None:
        self.assertEqual(encode_frame(b"abc"), b"\x00\x00\x00\x03abc")
        self.assertEqual(encode_frame(b""), b"\x00\x00\x00\x00")

    def test_fragmented_stream_reassembles(self) -> None:
        decoder = FrameDecoder()
        wire = encode_frame(b"hello") + encode_frame(b"world")
        payloads = []
        for index in range(len(wire)):
            payloads.extend(decoder.feed(wire[index:index + 1]))
        self.assertEqual(payloads, [b"hello", b"world"])
        self.assertEqual(decoder.pending_bytes, 0)

    def test_multiple_frames_in_one_read(self) -> None:
        decoder = FrameDecoder()
        self.assertEqual(
            decoder.feed(encode_frame(b"one") + encode_frame(b"two")),
            [b"one", b"two"],
        )

    def test_heartbeat_zero_length_is_ignored(self) -> None:
        decoder = FrameDecoder()
        self.assertEqual(decoder.feed(encode_frame(b"") + encode_frame(b"x")), [b"x"])

    def test_oversized_length_is_rejected(self) -> None:
        decoder = FrameDecoder(max_frame=16)
        with self.assertRaises(FrameError):
            decoder.feed(b"\x00\x00\x00\x11" + b"x" * 17)


class BridgeIntegrationTests(unittest.IsolatedAsyncioTestCase):
    async def asyncSetUp(self) -> None:
        ours, peer = socket.socketpair()
        ours.setblocking(True)
        peer.setblocking(False)
        self.peer = peer
        self.bridge = Bridge(
            spp=SocketSppLink(ours),
            host="127.0.0.1",
            port=0,
            heartbeat=0.05,
            max_frame=64,
            log=lambda _message: None,
        )
        self.port = await self.bridge.start()
        self.closed_task = asyncio.create_task(self.bridge.wait_closed())

    async def asyncTearDown(self) -> None:
        await self.bridge.close()
        self.closed_task.cancel()
        try:
            await self.closed_task
        except (asyncio.CancelledError, Exception):
            pass
        try:
            self.peer.close()
        except OSError:
            pass

    async def _connect(self):
        return await asyncio.open_connection("127.0.0.1", self.port)

    async def test_frames_forward_both_directions(self) -> None:
        reader, writer = await self._connect()
        try:
            writer.write(encode_frame(b"from-ios"))
            await writer.drain()
            received = await asyncio.wait_for(asyncio.to_thread(self._peer_recv, 8), 2)
            self.assertEqual(received, b"from-ios")

            self.peer.sendall(b"from-spp")
            frame = await asyncio.wait_for(reader.readexactly(4 + 8), 2)
            self.assertEqual(frame, encode_frame(b"from-spp"))
        finally:
            writer.close()
            await writer.wait_closed()

    def _peer_recv(self, count: int) -> bytes:
        import select

        chunks = bytearray()
        while len(chunks) < count:
            ready, _, _ = select.select([self.peer], [], [], 2.0)
            if not ready:
                break
            chunk = self.peer.recv(count - len(chunks))
            if not chunk:
                break
            chunks.extend(chunk)
        return bytes(chunks)

    async def test_serial_multi_command_order_and_fragmentation(self) -> None:
        reader, writer = await self._connect()
        try:
            first = encode_frame(b"cmd-1")
            second = encode_frame(b"cmd-2")
            writer.write(first[:2])
            await writer.drain()
            await asyncio.sleep(0.02)
            self.assertEqual(self._peer_recv_now(), b"")
            writer.write(first[2:] + second)
            await writer.drain()
            # Peer must see commands in order; read from peer in a thread.
            data = await asyncio.wait_for(asyncio.to_thread(self._peer_recv, len(b"cmd-1cmd-2")), 2)
            self.assertEqual(data, b"cmd-1cmd-2")

            self.peer.sendall(b"resp-1")
            self.peer.sendall(b"resp-2")
            decoder = FrameDecoder()
            collected = bytearray()
            frames = []
            while bytes(collected) != b"resp-1resp-2" and len(frames) < 32:
                raw = await asyncio.wait_for(reader.read(1024), 2)
                if not raw:
                    break
                payloads = decoder.feed(raw)
                frames.extend(payloads)
                for payload in payloads:
                    collected.extend(payload)
            # The bridge relays a byte stream; chunk boundaries are preserved
            # as frames but may combine or split a logical response.
            self.assertEqual(bytes(collected), b"resp-1resp-2")
        finally:
            writer.close()
            await writer.wait_closed()

    def _peer_recv_now(self) -> bytes:
        import select

        ready, _, _ = select.select([self.peer], [], [], 0)
        if not ready:
            return b""
        try:
            return self.peer.recv(1024)
        except BlockingIOError:
            return b""

    async def test_server_sends_heartbeat_when_idle(self) -> None:
        reader, writer = await self._connect()
        try:
            raw = await asyncio.wait_for(reader.readexactly(4), 1.0)
            self.assertEqual(raw, b"\x00\x00\x00\x00")
        finally:
            writer.close()
            await writer.wait_closed()

    async def test_oversized_frame_closes_only_client(self) -> None:
        reader, writer = await self._connect()
        try:
            writer.write(b"\x00\x00\x01\x00" + b"x" * 10)
            await writer.drain()
            raw = await asyncio.wait_for(reader.read(1), 2)
            self.assertEqual(raw, b"")
        finally:
            writer.close()
            await writer.wait_closed()

        # Server is still alive and accepts a well-behaved client afterwards.
        reader2, writer2 = await self._connect()
        try:
            writer2.write(encode_frame(b"ok"))
            await writer2.drain()
            data = await asyncio.wait_for(asyncio.to_thread(self._peer_recv, 2), 2)
            self.assertEqual(data, b"ok")
        finally:
            writer2.close()
            await writer2.wait_closed()


if __name__ == "__main__":
    unittest.main()
