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

#include "sys_event_service_proxy.h"

#include <cstring>

#include "hilog/log.h"
#include "ret_code.h"

#undef LOG_DOMAIN
#define LOG_DOMAIN 0xD002D08

#undef LOG_TAG
#define LOG_TAG "SYS_EVENT_SERVICE_PROXY"

namespace OHOS {
namespace HiviewDFX {
namespace {
/* funcId, align with server side dispatcher in hiview small adapter */
enum SysEventServiceFuncId {
    FUNC_ADD_LISTENER = 0,
    FUNC_REMOVE_LISTENER = 1,
    FUNC_QUERY = 2,
};

constexpr size_t MAX_IPC_IO_SIZE = 4096;

int ReplyHandler(IOwner owner, int code, IpcIo* reply)
{
    (void)owner;
    if (reply == nullptr || code != EC_SUCCESS) {
        return -1;
    }
    return 0;
}
} // namespace

SysEventServiceProxy::SysEventServiceProxy(IClientProxy* proxy) : proxy_(proxy)
{
}

bool SysEventServiceProxy::WriteRules(IpcIo& io, const std::vector<SysEventRule>& rules) const
{
    if (!WriteUint32(&io, static_cast<uint32_t>(rules.size()))) {
        return false;
    }
    for (const auto& rule : rules) {
        if (!rule.Marshalling(io)) {
            return false;
        }
    }
    return true;
}

bool SysEventServiceProxy::WriteQueryRules(IpcIo& io, const std::vector<SysEventQueryRule>& rules) const
{
    if (!WriteUint32(&io, static_cast<uint32_t>(rules.size()))) {
        return false;
    }
    for (const auto& rule : rules) {
        if (!rule.Marshalling(io)) {
            return false;
        }
    }
    return true;
}

int32_t SysEventServiceProxy::AddListener(const std::vector<SysEventRule>& rules, const SvcIdentity& callback)
{
    if (proxy_ == nullptr) {
        HILOG_ERROR(LOG_CORE, "service proxy is null.");
        return ERR_SYS_EVENT_SERVICE_NOT_FOUND;
    }
    uint8_t buffer[MAX_IPC_IO_SIZE] = {0};
    IpcIo io;
    IpcIoInit(&io, buffer, sizeof(buffer), 1);
    if (!WriteRules(io, rules)) {
        return ERR_CAN_NOT_WRITE_PARCEL;
    }
    if (!WriteRemoteObject(&io, &callback)) {
        return ERR_CAN_NOT_WRITE_REMOTE_OBJECT;
    }
    int ret = proxy_->Invoke(proxy_, FUNC_ADD_LISTENER, &io, nullptr, ReplyHandler);
    if (ret != EC_SUCCESS) {
        HILOG_ERROR(LOG_CORE, "invoke AddListener failed, ret=%{public}d.", ret);
        return ERR_CAN_NOT_SEND_REQ;
    }
    return EC_SUCCESS;
}

int32_t SysEventServiceProxy::RemoveListener(const SvcIdentity& callback)
{
    if (proxy_ == nullptr) {
        HILOG_ERROR(LOG_CORE, "service proxy is null.");
        return ERR_SYS_EVENT_SERVICE_NOT_FOUND;
    }
    uint8_t buffer[MAX_IPC_IO_SIZE] = {0};
    IpcIo io;
    IpcIoInit(&io, buffer, sizeof(buffer), 1);
    if (!WriteRemoteObject(&io, &callback)) {
        return ERR_CAN_NOT_WRITE_REMOTE_OBJECT;
    }
    int ret = proxy_->Invoke(proxy_, FUNC_REMOVE_LISTENER, &io, nullptr, ReplyHandler);
    if (ret != EC_SUCCESS) {
        HILOG_ERROR(LOG_CORE, "invoke RemoveListener failed, ret=%{public}d.", ret);
        return ERR_CAN_NOT_SEND_REQ;
    }
    return EC_SUCCESS;
}

int32_t SysEventServiceProxy::Query(const QueryArgument& queryArgument,
    const std::vector<SysEventQueryRule>& rules, const SvcIdentity& callback)
{
    if (proxy_ == nullptr) {
        HILOG_ERROR(LOG_CORE, "service proxy is null.");
        return ERR_SYS_EVENT_SERVICE_NOT_FOUND;
    }
    uint8_t buffer[MAX_IPC_IO_SIZE] = {0};
    IpcIo io;
    IpcIoInit(&io, buffer, sizeof(buffer), 1);
    if (!queryArgument.Marshalling(io)) {
        return ERR_CAN_NOT_WRITE_PARCEL;
    }
    if (!WriteQueryRules(io, rules)) {
        return ERR_CAN_NOT_WRITE_PARCEL;
    }
    if (!WriteRemoteObject(&io, &callback)) {
        return ERR_CAN_NOT_WRITE_REMOTE_OBJECT;
    }
    int ret = proxy_->Invoke(proxy_, FUNC_QUERY, &io, nullptr, ReplyHandler);
    if (ret != EC_SUCCESS) {
        HILOG_ERROR(LOG_CORE, "invoke Query failed, ret=%{public}d.", ret);
        return ERR_CAN_NOT_SEND_REQ;
    }
    return EC_SUCCESS;
}

} // namespace HiviewDFX
} // namespace OHOS
