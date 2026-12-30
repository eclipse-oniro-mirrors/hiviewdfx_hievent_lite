/*
 * Copyright (c) 2026 Huawei Device Co., Ltd.
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include "hisysevent_callback_stub.h"

#include <string>
#include <unistd.h>
#include <vector>

#include "hilog/log.h"
#include "serializer.h"

#undef LOG_DOMAIN
#define LOG_DOMAIN 0xD002D08

#undef LOG_TAG
#define LOG_TAG "HISYSEVENT_CALLBACK_STUB"

namespace OHOS {
namespace HiviewDFX {
namespace {
/* funcId, align with server side push code in sys_event_service_small */
constexpr uint32_t EVENT_PUSH_CODE = 0;
constexpr uint32_t QUERY_RESULT_CODE = 1;

std::string ReadStringFromIpc(IpcIo* io)
{
    size_t len = 0;
    const char* str = reinterpret_cast<const char*>(ReadString(io, &len));
    if (str == nullptr) {
        return "";
    }
    return std::string(str, len);
}
} // namespace

HiSysEventCallbackStub& HiSysEventCallbackStub::GetInstance()
{
    static HiSysEventCallbackStub instance;
    return instance;
}

void HiSysEventCallbackStub::Init()
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (isInited_) {
        return;
    }
    objectStub_.func = ClientIpcInterfaceMsgHandle;
    objectStub_.args = this;
    objectStub_.isRemote = false;
    clientIdentity_.handle = IPC_INVALID_HANDLE;
    clientIdentity_.token = static_cast<uint32_t>(getpid());
    clientIdentity_.cookie = reinterpret_cast<uintptr_t>(&objectStub_);
    isInited_ = true;
}

const SvcIdentity& HiSysEventCallbackStub::GetSvcIdentity()
{
    Init();
    return clientIdentity_;
}

void HiSysEventCallbackStub::AddListener(const std::shared_ptr<HiSysEventBaseListener> listener)
{
    if (listener == nullptr) {
        return;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    listeners_.remove(listener);
    listeners_.push_back(listener);
}

void HiSysEventCallbackStub::RemoveListener(const std::shared_ptr<HiSysEventBaseListener> listener)
{
    std::lock_guard<std::mutex> lock(mutex_);
    listeners_.remove(listener);
}

void HiSysEventCallbackStub::SetQueryCallback(const std::shared_ptr<HiSysEventBaseQueryCallback> callback)
{
    // last-registration-wins and one-shot consumption semantics, see TestHiSysEventQ5:
    // sequential rapid queries rely on the overwrite behavior, so a pending callback
    // is intentionally replaced instead of rejecting the new registration
    std::lock_guard<std::mutex> lock(mutex_);
    queryCallback_ = callback;
}

int32_t HiSysEventCallbackStub::ClientIpcInterfaceMsgHandle(uint32_t code, IpcIo* data, IpcIo* reply,
    MessageOption option)
{
    if (data == nullptr) {
        HILOG_ERROR(LOG_CORE, "invalid ipc data.");
        return -1;
    }
    HiSysEventCallbackStub* stub = reinterpret_cast<HiSysEventCallbackStub*>(option.args);
    if (stub == nullptr) {
        stub = &GetInstance();
    }
    return stub->Dispatch(code, data, reply, option);
}

int32_t HiSysEventCallbackStub::Dispatch(uint32_t code, IpcIo* data, IpcIo* reply, MessageOption option)
{
    (void)reply;
    (void)option;
    switch (code) {
        case EVENT_PUSH_CODE:
            HandleEventPush(data);
            return 0;
        case QUERY_RESULT_CODE:
            HandleQueryResult(data);
            return 0;
        default:
            HILOG_WARN(LOG_CORE, "unknown push code %{public}u.", code);
            return -1;
    }
}

void HiSysEventCallbackStub::HandleEventPush(IpcIo* data)
{
    std::string domain = ReadStringFromIpc(data);
    std::string eventName = ReadStringFromIpc(data);
    uint32_t eventType = 0;
    if (!ReadUint32(data, &eventType)) {
        HILOG_ERROR(LOG_CORE, "failed to read event type.");
        return;
    }
    std::string jsonStr = ReadStringFromIpc(data);
    int64_t seq = 0;
    if (!ReadInt64(data, &seq)) {
        HILOG_ERROR(LOG_CORE, "failed to read event seq.");
        return;
    }

    std::vector<std::shared_ptr<HiSysEventBaseListener>> listeners;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto& listener : listeners_) {
            listeners.push_back(listener);
        }
    }
    for (auto& listener : listeners) {
        listener->OnEvent(domain, eventName, static_cast<int>(eventType), jsonStr);
    }
    (void)seq;
}

void HiSysEventCallbackStub::HandleQueryResult(IpcIo* data)
{
    int32_t reason = 0;
    if (!ReadInt32(data, &reason)) {
        HILOG_ERROR(LOG_CORE, "failed to read query reason.");
        return;
    }
    int32_t count = 0;
    if (!ReadInt32(data, &count)) {
        HILOG_ERROR(LOG_CORE, "failed to read query count.");
        return;
    }
    std::vector<std::string> events;
    std::vector<int64_t> seqs;
    for (int32_t i = 0; i < count; ++i) {
        std::string domain = ReadStringFromIpc(data);
        std::string eventName = ReadStringFromIpc(data);
        if (domain.empty() && eventName.empty()) {
            // no valid entry left in the parcel, stop to keep events and seqs consistent
            HILOG_ERROR(LOG_CORE, "domain or eventName is empty.");
            return;
        }
        int32_t eventType = 0;
        if (!ReadInt32(data, &eventType)) {
            return;
        }
        std::string jsonStr = ReadStringFromIpc(data);
        if (jsonStr.empty()) {
            return;
        }
        events.push_back(jsonStr);
        int64_t seq = 0;
        if (!ReadInt64(data, &seq)) {
            events.pop_back();
            return;
        }
        seqs.push_back(seq);
    }
    int64_t totalSeq = 0;
    (void)ReadInt64(data, &totalSeq);

    std::shared_ptr<HiSysEventBaseQueryCallback> callback;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        callback = queryCallback_;
        queryCallback_ = nullptr;
    }
    if (callback != nullptr) {
        callback->OnQuery(events, seqs);
        callback->OnComplete(reason, count, totalSeq);
    }
}
} // namespace HiviewDFX
} // namespace OHOS
