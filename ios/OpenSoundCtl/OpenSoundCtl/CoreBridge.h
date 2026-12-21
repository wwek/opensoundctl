/* OpenSoundCtl - open source Bluetooth audio peripheral control.
 * Copyright (C) 2026 OpenSoundCtl contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Objective-C facade over the pure C++20 core. A transport is supplied from
 * Swift (Network.framework framed TCP client); all other platform differences
 * stay behind opensoundctl::ITransport.
 */
#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

/// Callbacks used by CoreBridge's C++ ITransport adapter. Implemented in Swift.
@protocol OSCTransport <NSObject>
- (BOOL)oscOpen;
- (void)oscClose;
- (BOOL)oscIsOpen;
- (BOOL)oscWrite:(NSData *)data;
/// Return the next chunk of de-framed bytes, or nil on timeout/closed.
- (nullable NSData *)oscReadTimeoutMs:(NSInteger)timeoutMs;
/// 1 invalid address, 2 timeout, 3 unreachable/refused, 4 closed, 5 bad frame.
- (NSInteger)oscErrorCode;
- (NSString *)oscErrorDescription;
@end

@interface CoreBridge : NSObject

/// Initialization always succeeds; a bad profile leaves the session unusable
/// and reports the parse error from `connect`/`lastError`.
- (instancetype)initWithTransport:(id<OSCTransport>)transport
                      profileJSON:(NSString *)profileJSON NS_DESIGNATED_INITIALIZER;
- (instancetype)init NS_UNAVAILABLE;

/// Human readable message for the most recent failed call.
@property (nonatomic, readonly, nullable) NSString *lastError;

- (BOOL)connect;
- (void)closeSession;

- (nullable NSNumber *)volumeGet;
- (BOOL)volumeSet:(int)value;
- (nullable NSString *)eqGet;
- (BOOL)eqSet:(NSString *)style;
- (nullable NSNumber *)safetyGet;
- (BOOL)safetySet:(BOOL)enabled;
- (nullable NSNumber *)subwooferGet;
- (nullable NSString *)statusText;
- (nullable NSString *)infoText;

@end

NS_ASSUME_NONNULL_END
