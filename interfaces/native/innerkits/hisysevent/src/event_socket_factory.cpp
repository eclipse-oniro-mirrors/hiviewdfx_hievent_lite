/*
 * Copyright (c) 2025 Huawei Device Co., Ltd.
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

#include "event_socket_factory.h"

#include "def.h"
#include "hisysevent.h"
#include "hilog/log.h"
#include "raw_data_base_def.h"

#include <string>

#undef LOG_DOMAIN
#define LOG_DOMAIN 0xD002D08

#undef LOG_TAG
#define LOG_TAG "EVENT_SOCKET_FACTORY"

namespace OHOS {
namespace HiviewDFX {
namespace {
/* small设备仅使用单个hisysevent socket（高优先级通道hisysevent_fast已合并）：
   所有事件（含原高优类故障/卡顿事件）统一经普通通道上报，接收端由
   hiview EventServer单socket轮询处理 */
struct sockaddr_un normalAddr = {
    .sun_family = AF_UNIX,
    .sun_path = "/dev/unix/socket/hisysevent",
};
}

EventSocket& EventSocketFactory::GetEventSocket(RawData& data)
{
    (void)data;
    return normalAddr;
}
}
}
