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

#ifndef HISYSEVENT_CALLBACK_STUB_H
#define HISYSEVENT_CALLBACK_STUB_H

#include <list>
#include <memory>
#include <mutex>

#include "hisysevent_base_listener.h"
#include "hisysevent_base_query_callback.h"
#include "ipc_skeleton.h"

namespace OHOS {
namespace HiviewDFX {
/* small设备：客户端匿名接收stub（仿device_manager IpcClientStub）。
   服务端通过 samgr_lite IPC 的 SendRequest 主动推送事件/查询结果到本进程，
   本stub作为匿名IpcObjectStub接收并分发给用户listener/query callback。 */
class HiSysEventCallbackStub {
public:
    static HiSysEventCallbackStub& GetInstance();

    const SvcIdentity& GetSvcIdentity();
    void AddListener(const std::shared_ptr<HiSysEventBaseListener> listener);
    void RemoveListener(const std::shared_ptr<HiSysEventBaseListener> listener);
    void SetQueryCallback(const std::shared_ptr<HiSysEventBaseQueryCallback> callback);

private:
    HiSysEventCallbackStub() = default;
    ~HiSysEventCallbackStub() = default;
    HiSysEventCallbackStub(const HiSysEventCallbackStub&) = delete;
    HiSysEventCallbackStub& operator=(const HiSysEventCallbackStub&) = delete;

    void Init();
    int32_t Dispatch(uint32_t code, IpcIo* data, IpcIo* reply, MessageOption option);
    void HandleEventPush(IpcIo* data);
    void HandleQueryResult(IpcIo* data);
    static int32_t ClientIpcInterfaceMsgHandle(uint32_t code, IpcIo* data, IpcIo* reply,
        MessageOption option);

private:
    std::mutex mutex_;
    bool isInited_ = false;
    IpcObjectStub objectStub_ = {};
    SvcIdentity clientIdentity_ = { IPC_INVALID_HANDLE, 0, 0 };
    std::list<std::shared_ptr<HiSysEventBaseListener>> listeners_;
    std::shared_ptr<HiSysEventBaseQueryCallback> queryCallback_;
};
} // namespace HiviewDFX
} // namespace OHOS

#endif // HISYSEVENT_CALLBACK_STUB_H