/*
 * Copyright (c) 2021-2022 Huawei Device Co., Ltd.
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

#include "query_sys_event_callback_stub.h"

#include <cstdint>
#include <string>
#include <vector>

#include "ash_mem_utils.h"
#include "errors.h"
#include "hilog/log.h"
#include "ipc_object_stub.h"
#include "ipc_types.h"

#undef LOG_DOMAIN
#define LOG_DOMAIN 0xD002D08

#undef LOG_TAG
#define LOG_TAG "HISYSEVENT_CALLBACK_STUB"

namespace OHOS {
namespace HiviewDFX {
namespace {
int32_t HandleOnQuery(QuerySysEventCallbackStub &stub, MessageParcel &data)
{
    std::vector<std::u16string> sysEvent;
    if (!AshMemUtils::ReadBulkData(data, sysEvent)) {
        HILOG_ERROR(LOG_CORE, "parcel read sys event failed.");
        return ERR_FLATTEN_OBJECT;
    }
    std::vector<int64_t> seq;
    if (!data.ReadInt64Vector(&seq)) {
        HILOG_ERROR(LOG_CORE, "parcel read seq failed.");
        return ERR_FLATTEN_OBJECT;
    }
    stub.OnQuery(sysEvent, seq);
    return ERR_OK;
}

int32_t HandleOnComplete(QuerySysEventCallbackStub &stub, MessageParcel &data)
{
    int32_t reason = 0;
    if (!data.ReadInt32(reason)) {
        HILOG_ERROR(LOG_CORE, "parcel read reason failed.");
        return ERR_FLATTEN_OBJECT;
    }
    int32_t total = 0;
    if (!data.ReadInt32(total)) {
        HILOG_ERROR(LOG_CORE, "parcel read total failed.");
        return ERR_FLATTEN_OBJECT;
    }
    int64_t seq = 0;
    if (!data.ReadInt64(seq)) {
        HILOG_ERROR(LOG_CORE, "parcel read seq failed.");
        return ERR_FLATTEN_OBJECT;
    }
    stub.OnComplete(reason, total, seq);
    return ERR_OK;
}
} // namespace

int32_t QuerySysEventCallbackStub::OnRemoteRequest(uint32_t code, MessageParcel& data,
    MessageParcel& reply, MessageOption& option)
{
    std::u16string descripter = QuerySysEventCallbackStub::GetDescriptor();
    std::u16string remoteDescripter = data.ReadInterfaceToken();
    if (descripter != remoteDescripter) {
        HILOG_ERROR(LOG_CORE, "read descriptor failed.");
        return ERR_INVALID_VALUE;
    }
    switch (code) {
        case ON_QUERY:
            return HandleOnQuery(*this, data);
        case ON_COMPLETE:
            return HandleOnComplete(*this, data);
        default:
            return IPCObjectStub::OnRemoteRequest(code, data, reply, option);
    }
}
} // namespace HiviewDFX
} // namespace OHOS
