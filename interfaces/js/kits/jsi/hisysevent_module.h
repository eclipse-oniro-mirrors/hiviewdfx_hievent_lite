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

#ifndef HIEVENT_LITE_INTERFACES_JS_KITS_JSI_HISYSEVENT_MODULE_H
#define HIEVENT_LITE_INTERFACES_JS_KITS_JSI_HISYSEVENT_MODULE_H

#include "jsi/jsi.h"

namespace OHOS {
namespace ACELite {
class HisyseventModule {
public:
    HisyseventModule() = default;
    ~HisyseventModule() = default;
    static JSIValue Write(const JSIValue thisVal, const JSIValue *args, uint8_t argsNum);
};
} // namespace ACELite
} // namespace OHOS

#endif // HIEVENT_LITE_INTERFACES_JS_KITS_JSI_HISYSEVENT_MODULE_H
