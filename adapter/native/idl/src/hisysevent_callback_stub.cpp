/*
 * Copyright (c) 2021-2026 Huawei Device Co., Ltd.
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
    // token掺入pid：同一二进制多进程实例的stub单例地址（cookie）相同，
    // 服务端按SvcIdentity(handle+token+cookie)区分订阅者时会被判为同一订阅者
    // 导致后注册覆盖先注册（多窗口订阅只有一个收到事件）；掺pid后标识进程唯一。
    // 注：cookie保持stub地址不变（收包侧按tr->cookie反查ObjectStub，不可改）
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
        (void)ReadStringFromIpc(data); // domain
        (void)ReadStringFromIpc(data); // eventName
        int32_t eventType = 0;
        if (!ReadInt32(data, &eventType)) {
            break;
        }
        events.push_back(ReadStringFromIpc(data));
        int64_t seq = 0;
        if (!ReadInt64(data, &seq)) {
            break;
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
