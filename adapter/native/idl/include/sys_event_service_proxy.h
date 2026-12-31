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

#ifndef OHOS_HIVIEWDFX_SYS_EVENT_SERVICE_PROXY_H
#define OHOS_HIVIEWDFX_SYS_EVENT_SERVICE_PROXY_H

#include <cstdint>
#include <memory>
#include <vector>

#include "iproxy_client.h"
#include "query_argument.h"
#include "sys_event_query_rule.h"
#include "sys_event_rule.h"

namespace OHOS {
namespace HiviewDFX {
class SysEventServiceProxy {
public:
    explicit SysEventServiceProxy(IClientProxy* proxy);
    ~SysEventServiceProxy() = default;

    int32_t AddListener(const std::vector<SysEventRule>& rules, const SvcIdentity& callback);
    int32_t RemoveListener(const SvcIdentity& callback);
    int32_t Query(const QueryArgument& queryArgument, const std::vector<SysEventQueryRule>& rules,
        const SvcIdentity& callback);

private:
    bool WriteRules(IpcIo& io, const std::vector<SysEventRule>& rules) const;
    bool WriteQueryRules(IpcIo& io, const std::vector<SysEventQueryRule>& rules) const;

    IClientProxy* proxy_ = nullptr;
};
} // namespace HiviewDFX
} // namespace OHOS

#endif // OHOS_HIVIEWDFX_SYS_EVENT_SERVICE_PROXY_H
