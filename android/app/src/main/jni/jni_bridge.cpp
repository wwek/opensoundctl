/* OpenSoundCtl - open source Bluetooth audio peripheral control.
 * Copyright (C) 2026 OpenSoundCtl contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * JNI bridge: a Kotlin SPP socket feeds raw bytes into the platform-independent
 * C++ core, which exposes typed capabilities back to the Compose UI.
 */
#include <jni.h>

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <unordered_set>
#include <vector>

#include "opensoundctl/registry.hpp"
#include "opensoundctl/session.hpp"

namespace {

using namespace opensoundctl;

class JniTransport final : public ITransport {
public:
    JniTransport(JavaVM* jvm, JNIEnv* env, jobject owner) : jvm_(jvm), owner_(env->NewGlobalRef(owner)) {
        jclass cls = env->GetObjectClass(owner);
        open_id_ = env->GetMethodID(cls, "nativeOpen", "()Z");
        close_id_ = env->GetMethodID(cls, "nativeClose", "()Z");
        write_id_ = env->GetMethodID(cls, "nativeWrite", "([B)Z");
        env->DeleteLocalRef(cls);
    }

    ~JniTransport() override {
        if (jvm_ != nullptr && owner_ != nullptr) {
            JNIEnv* env = nullptr;
            if (jvm_->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) == JNI_OK) {
                env->DeleteGlobalRef(owner_);
            }
        }
    }

    TransportStatus open() override {
        opened_ = call_bool(open_id_);
        return opened_ ? TransportStatus::Ok : TransportStatus::Error;
    }

    void close() override {
        opened_ = false;
        (void)call_bool(close_id_);
        {
            std::lock_guard<std::mutex> lock(mutex_);
            queue_.clear();
        }
        condition_.notify_all();
    }

    [[nodiscard]] bool is_open() const override { return opened_; }

    TransportStatus write(const Bytes& data) override {
        JNIEnv* env = environment();
        if (env == nullptr || owner_ == nullptr || write_id_ == nullptr) {
            return TransportStatus::Error;
        }
        jbyteArray array = env->NewByteArray(static_cast<jsize>(data.size()));
        if (array == nullptr) {
            return TransportStatus::Error;
        }
        env->SetByteArrayRegion(array, 0, static_cast<jsize>(data.size()),
                                reinterpret_cast<const jbyte*>(data.data()));
        const jboolean ok = env->CallBooleanMethod(owner_, write_id_, array);
        env->DeleteLocalRef(array);
        if (env->ExceptionCheck()) {
            env->ExceptionClear();
            return TransportStatus::Error;
        }
        return ok == JNI_TRUE ? TransportStatus::Ok : TransportStatus::Error;
    }

    TransportStatus read(Bytes& out, const std::chrono::milliseconds timeout) override {
        out.clear();
        std::unique_lock<std::mutex> lock(mutex_);
        const auto deadline = std::chrono::steady_clock::now() + timeout;
        const bool available = condition_.wait_until(lock, deadline,
                                                     [this] { return !queue_.empty(); });
        if (!available) {
            return TransportStatus::Timeout;
        }
        out = std::move(queue_.front());
        queue_.pop_front();
        return TransportStatus::Ok;
    }

    void set_notification(Notification callback) override { notification_ = std::move(callback); }

    void push_bytes(const Bytes& bytes) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            queue_.push_back(bytes);
        }
        condition_.notify_one();
        if (notification_) {
            notification_(bytes);
        }
    }

private:
    JNIEnv* environment() const {
        JNIEnv* env = nullptr;
        if (jvm_->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) == JNI_OK) {
            return env;
        }
        if (jvm_->AttachCurrentThread(&env, nullptr) == JNI_OK) {
            return env;
        }
        return nullptr;
    }

    bool call_bool(jmethodID method) {
        JNIEnv* env = environment();
        if (env == nullptr || owner_ == nullptr || method == nullptr) {
            return false;
        }
        const jboolean result = env->CallBooleanMethod(owner_, method);
        if (env->ExceptionCheck()) {
            env->ExceptionClear();
            return false;
        }
        return result == JNI_TRUE;
    }

    JavaVM* jvm_;
    jobject owner_;
    jmethodID open_id_{nullptr};
    jmethodID close_id_{nullptr};
    jmethodID write_id_{nullptr};
    std::mutex mutex_;
    std::condition_variable condition_;
    std::deque<Bytes> queue_;
    Notification notification_;
    bool opened_{false};
};

struct Handle {
    std::unique_ptr<JniTransport> transport;
    std::unique_ptr<Session> session;
};

// Serialises JNI destruction with the Kotlin reader thread's pushData callback.
std::mutex g_handles_mutex;
std::unordered_set<Handle*> g_live_handles;

Handle* as_handle(jlong value) { return reinterpret_cast<Handle*>(value); }

void throw_state(JNIEnv* env, const std::string& message) {
    jclass cls = env->FindClass("java/lang/IllegalStateException");
    if (cls != nullptr) {
        env->ThrowNew(cls, message.c_str());
        env->DeleteLocalRef(cls);
    }
}

std::string to_string(JNIEnv* env, jstring value) {
    if (value == nullptr) {
        return {};
    }
    const char* chars = env->GetStringUTFChars(value, nullptr);
    const std::string result = chars == nullptr ? std::string() : std::string(chars);
    if (chars != nullptr) {
        env->ReleaseStringUTFChars(value, chars);
    }
    return result;
}

jstring to_jstring(JNIEnv* env, const std::string& value) {
    return env->NewStringUTF(value.c_str());
}

template <typename Action>
auto guarded(JNIEnv* env, jlong handle_value, Action&& action, decltype(action(nullptr)) fallback)
    -> decltype(fallback) {
    Handle* handle = as_handle(handle_value);
    if (handle == nullptr || handle->session == nullptr) {
        throw_state(env, "native session has been released");
        return fallback;
    }
    const Result connected = handle->session->connect();
    if (!connected.ok()) {
        throw_state(env, connected.message);
        return fallback;
    }
    return action(handle->session.get());
}

std::string status_text(const DeviceStatus& status) {
    std::ostringstream out;
    if (status.volume) out << "volume=" << static_cast<int>(*status.volume) << '\n';
    if (status.source) out << "source=" << *status.source << '\n';
    if (status.subwoofer_connected) {
        out << "subwoofer=" << (*status.subwoofer_connected ? "connected" : "disconnected") << '\n';
    }
    if (status.safety_mode) out << "safety=" << (*status.safety_mode ? "on" : "off") << '\n';
    if (status.a2dp_connected) out << "a2dp=" << (*status.a2dp_connected ? "connected" : "disconnected") << '\n';
    if (status.avrcp_connected) out << "avrcp=" << (*status.avrcp_connected ? "connected" : "disconnected") << '\n';
    return out.str();
}

std::string info_text(const DiagnosticInfo& info) {
    std::ostringstream out;
    if (info.api_version) out << "api_version=" << *info.api_version << '\n';
    if (info.module_id) out << "module_id=" << *info.module_id << '\n';
    if (info.application_version) out << "application_version=" << *info.application_version << '\n';
    if (info.rssi) out << "rssi=" << static_cast<int>(*info.rssi) << '\n';
    if (info.battery) out << "battery=" << static_cast<int>(*info.battery) << '\n';
    return out.str();
}

} // namespace

extern "C" {

JNIEXPORT jlong JNICALL Java_org_opensoundctl_app_NativeBridge_create(
    JNIEnv* env, jclass, jstring profile_json, jobject transport) {
    DeviceProfile profile;
    const Result parsed = parse_profile_json(to_string(env, profile_json), profile);
    if (!parsed.ok()) {
        throw_state(env, parsed.message);
        return 0;
    }
    JavaVM* jvm = nullptr;
    if (env->GetJavaVM(&jvm) != JNI_OK || jvm == nullptr) {
        throw_state(env, "cannot access JavaVM");
        return 0;
    }
    auto native_transport = std::make_unique<JniTransport>(jvm, env, transport);
    auto session = std::make_unique<Session>(*native_transport, profile);
    auto handle = std::make_unique<Handle>();
    handle->transport = std::move(native_transport);
    handle->session = std::move(session);
    Handle* raw = handle.release();
    {
        std::lock_guard<std::mutex> lock(g_handles_mutex);
        g_live_handles.insert(raw);
    }
    return reinterpret_cast<jlong>(raw);
}

JNIEXPORT void JNICALL Java_org_opensoundctl_app_NativeBridge_destroy(JNIEnv*, jclass, jlong value) {
    Handle* handle = as_handle(value);
    {
        std::lock_guard<std::mutex> lock(g_handles_mutex);
        const auto it = g_live_handles.find(handle);
        if (it == g_live_handles.end()) {
            return;
        }
        g_live_handles.erase(it);
    }
    delete handle;
}

JNIEXPORT void JNICALL Java_org_opensoundctl_app_NativeBridge_pushData(
    JNIEnv* env, jclass, jlong value, jbyteArray data) {
    if (data == nullptr) {
        return;
    }
    const jsize size = env->GetArrayLength(data);
    Bytes bytes(static_cast<std::size_t>(size));
    if (size > 0) {
        env->GetByteArrayRegion(data, 0, size, reinterpret_cast<jbyte*>(bytes.data()));
    }
    std::lock_guard<std::mutex> lock(g_handles_mutex);
    const auto it = g_live_handles.find(as_handle(value));
    if (it != g_live_handles.end()) {
        (*it)->transport->push_bytes(bytes);
    }
}

JNIEXPORT jboolean JNICALL Java_org_opensoundctl_app_NativeBridge_connect(
    JNIEnv* env, jclass, jlong value) {
    Handle* handle = as_handle(value);
    if (handle == nullptr) {
        throw_state(env, "native session has been released");
        return JNI_FALSE;
    }
    return handle->session->connect().ok() ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT void JNICALL Java_org_opensoundctl_app_NativeBridge_close(
    JNIEnv*, jclass, jlong value) {
    Handle* handle = as_handle(value);
    if (handle != nullptr) {
        handle->session->close();
    }
}

JNIEXPORT jint JNICALL Java_org_opensoundctl_app_NativeBridge_volumeGet(
    JNIEnv* env, jclass, jlong value) {
    return guarded(env, value, [env](Session* session) -> jint {
        std::uint8_t volume = 0;
        const Result result = session->volume().get(volume);
        if (!result.ok()) {
            throw_state(env, result.message);
            return -1;
        }
        return static_cast<jint>(volume);
    }, static_cast<jint>(-1));
}

JNIEXPORT void JNICALL Java_org_opensoundctl_app_NativeBridge_volumeSet(
    JNIEnv* env, jclass, jlong value, jint volume) {
    (void)guarded(env, value, [env, volume](Session* session) -> jint {
        const Result result = session->volume().set(static_cast<std::uint8_t>(volume));
        if (!result.ok()) {
            throw_state(env, result.message);
        }
        return 0;
    }, static_cast<jint>(-1));
}

JNIEXPORT void JNICALL Java_org_opensoundctl_app_NativeBridge_volumeStep(
    JNIEnv* env, jclass, jlong value, jint delta) {
    (void)guarded(env, value, [env, delta](Session* session) -> jint {
        const Result result = session->volume().step(static_cast<int>(delta));
        if (!result.ok()) {
            throw_state(env, result.message);
        }
        return 0;
    }, static_cast<jint>(-1));
}

JNIEXPORT jstring JNICALL Java_org_opensoundctl_app_NativeBridge_eqGet(
    JNIEnv* env, jclass, jlong value) {
    return guarded(env, value, [env](Session* session) -> jstring {
        EqStyle style = EqStyle::Custom;
        const Result result = session->eq().get(style);
        if (!result.ok()) {
            throw_state(env, result.message);
            return to_jstring(env, "custom");
        }
        return to_jstring(env, eq_style_name(style));
    }, to_jstring(env, "custom"));
}

JNIEXPORT void JNICALL Java_org_opensoundctl_app_NativeBridge_eqSet(
    JNIEnv* env, jclass, jlong value, jstring style) {
    const std::string name = to_string(env, style);
    (void)guarded(env, value, [env, name](Session* session) -> jint {
        const Result result = session->eq().set_named(name);
        if (!result.ok()) {
            throw_state(env, result.message);
        }
        return 0;
    }, static_cast<jint>(-1));
}

JNIEXPORT jbyteArray JNICALL Java_org_opensoundctl_app_NativeBridge_rawRequest(
    JNIEnv* env, jclass, jlong value, jint command, jbyteArray payload) {
    Handle* handle = as_handle(value);
    if (handle == nullptr) {
        throw_state(env, "native session has been released");
        return nullptr;
    }
    Bytes request;
    if (payload != nullptr) {
        const jsize size = env->GetArrayLength(payload);
        request.resize(static_cast<std::size_t>(size));
        if (size > 0) {
            env->GetByteArrayRegion(payload, 0, size, reinterpret_cast<jbyte*>(request.data()));
        }
    }
    Frame response;
    const Result result = handle->session->client().request(
        static_cast<std::uint16_t>(command), request, response);
    if (!result.ok()) {
        throw_state(env, result.message);
        return nullptr;
    }
    jbyteArray out = env->NewByteArray(static_cast<jsize>(response.payload.size()));
    if (out != nullptr && !response.payload.empty()) {
        env->SetByteArrayRegion(out, 0, static_cast<jsize>(response.payload.size()),
                                reinterpret_cast<const jbyte*>(response.payload.data()));
    }
    return out;
}

JNIEXPORT jstring JNICALL Java_org_opensoundctl_app_NativeBridge_status(
    JNIEnv* env, jclass, jlong value) {
    return guarded(env, value, [env](Session* session) -> jstring {
        DeviceStatus status;
        std::string notes;
        const Result result = session->status(status, notes);
        if (!result.ok()) {
            throw_state(env, result.message);
        }
        return to_jstring(env, status_text(status));
    }, to_jstring(env, ""));
}

JNIEXPORT jstring JNICALL Java_org_opensoundctl_app_NativeBridge_info(
    JNIEnv* env, jclass, jlong value) {
    return guarded(env, value, [env](Session* session) -> jstring {
        DiagnosticInfo info;
        std::string notes;
        const Result result = session->info(info, notes);
        if (!result.ok()) {
            throw_state(env, result.message);
        }
        return to_jstring(env, info_text(info));
    }, to_jstring(env, ""));
}

JNIEXPORT jboolean JNICALL Java_org_opensoundctl_app_NativeBridge_subwooferConnected(
    JNIEnv* env, jclass, jlong value) {
    return guarded(env, value, [env](Session* session) -> jboolean {
        bool connected = false;
        const Result result = session->subwoofer().get(connected);
        if (!result.ok()) {
            throw_state(env, result.message);
            return JNI_FALSE;
        }
        return connected ? JNI_TRUE : JNI_FALSE;
    }, JNI_FALSE);
}

JNIEXPORT jboolean JNICALL Java_org_opensoundctl_app_NativeBridge_safetyEnabled(
    JNIEnv* env, jclass, jlong value) {
    return guarded(env, value, [env](Session* session) -> jboolean {
        bool enabled = false;
        const Result result = session->safety_mode().get(enabled);
        if (!result.ok()) {
            throw_state(env, result.message);
            return JNI_FALSE;
        }
        return enabled ? JNI_TRUE : JNI_FALSE;
    }, JNI_FALSE);
}

JNIEXPORT void JNICALL Java_org_opensoundctl_app_NativeBridge_safetySet(
    JNIEnv* env, jclass, jlong value, jboolean enabled) {
    (void)guarded(env, value, [env, enabled](Session* session) -> jint {
        const Result result = session->safety_mode().set(enabled == JNI_TRUE);
        if (!result.ok()) {
            throw_state(env, result.message);
        }
        return 0;
    }, static_cast<jint>(-1));
}

} // extern "C"
