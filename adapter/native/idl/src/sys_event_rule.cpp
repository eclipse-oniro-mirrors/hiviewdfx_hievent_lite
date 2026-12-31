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

#include "sys_event_rule.h"

namespace OHOS {
namespace HiviewDFX {
bool SysEventRule::Marshalling(IpcIo& io) const
{
    if (!WriteString(&io, domain.c_str())) {
        return false;
    }
    if (!WriteString(&io, eventName.c_str())) {
        return false;
    }
    if (!WriteString(&io, tag.c_str())) {
        return false;
    }
    if (!WriteUint32(&io, ruleType)) {
        return false;
    }
    if (!WriteUint32(&io, eventType)) {
        return false;
    }
    return true;
}

bool SysEventRule::Unmarshalling(IpcIo& io, SysEventRule& rule)
{
    size_t len = 0;
    uint8_t* str = nullptr;
    str = ReadString(&io, &len);
    if (str == nullptr) {
        return false;
    }
    rule.domain = std::string(reinterpret_cast<const char*>(str), len);
    str = ReadString(&io, &len);
    if (str == nullptr) {
        return false;
    }
    rule.eventName = std::string(reinterpret_cast<const char*>(str), len);
    str = ReadString(&io, &len);
    if (str == nullptr) {
        return false;
    }
    rule.tag = std::string(reinterpret_cast<const char*>(str), len);
    if (!ReadUint32(&io, &rule.ruleType)) {
        return false;
    }
    if (!ReadUint32(&io, &rule.eventType)) {
        return false;
    }
    return true;
}
} // namespace HiviewDFX
} // namespace OHOS
