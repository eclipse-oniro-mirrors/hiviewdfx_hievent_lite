/*
 * Copyright (c) 2022-2026 Huawei Device Co., Ltd.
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

#include "query_argument.h"

namespace OHOS {
namespace HiviewDFX {
bool QueryArgument::Marshalling(IpcIo& io) const
{
    if (!WriteInt64(&io, beginTime)) {
        return false;
    }
    if (!WriteInt64(&io, endTime)) {
        return false;
    }
    if (!WriteInt32(&io, maxEvents)) {
        return false;
    }
    if (!WriteInt64(&io, fromSeq)) {
        return false;
    }
    if (!WriteInt64(&io, toSeq)) {
        return false;
    }
    return true;
}

bool QueryArgument::Unmarshalling(IpcIo& io, QueryArgument& arg)
{
    if (!ReadInt64(&io, &arg.beginTime)) {
        return false;
    }
    if (!ReadInt64(&io, &arg.endTime)) {
        return false;
    }
    if (!ReadInt32(&io, &arg.maxEvents)) {
        return false;
    }
    if (!ReadInt64(&io, &arg.fromSeq)) {
        return false;
    }
    if (!ReadInt64(&io, &arg.toSeq)) {
        return false;
    }
    return true;
}
} // namespace HiviewDFX
} // namespace OHOS
