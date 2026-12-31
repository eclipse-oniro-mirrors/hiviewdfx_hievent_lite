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

#include "sys_event_query_rule.h"

namespace OHOS {
namespace HiviewDFX {
bool SysEventQueryRule::Marshalling(IpcIo& io) const
{
    if (!WriteString(&io, domain.c_str())) {
        return false;
    }
    if (!WriteUint32(&io, static_cast<uint32_t>(eventList.size()))) {
        return false;
    }
    for (const auto& event : eventList) {
        if (!WriteString(&io, event.c_str())) {
            return false;
        }
    }
    if (!WriteUint32(&io, ruleType)) {
        return false;
    }
    if (!WriteUint32(&io, eventType)) {
        return false;
    }
    if (!WriteString(&io, condition.c_str())) {
        return false;
    }
    return true;
}

bool SysEventQueryRule::Unmarshalling(IpcIo& io, SysEventQueryRule& rule)
{
    size_t len = 0;
    uint8_t* str = nullptr;
    str = ReadString(&io, &len);
    if (str == nullptr) {
        return false;
    }
    rule.domain = std::string(reinterpret_cast<const char*>(str), len);
    uint32_t eventNum = 0;
    if (!ReadUint32(&io, &eventNum)) {
        return false;
    }
    rule.eventList.clear();
    for (uint32_t i = 0; i < eventNum; ++i) {
        str = ReadString(&io, &len);
        if (str == nullptr) {
            return false;
        }
        rule.eventList.emplace_back(reinterpret_cast<const char*>(str), len);
    }
    if (!ReadUint32(&io, &rule.ruleType)) {
        return false;
    }
    if (!ReadUint32(&io, &rule.eventType)) {
        return false;
    }
    str = ReadString(&io, &len);
    if (str == nullptr) {
        return false;
    }
    rule.condition = std::string(reinterpret_cast<const char*>(str), len);
    return true;
}
} // namespace HiviewDFX
} // namespace OHOS
