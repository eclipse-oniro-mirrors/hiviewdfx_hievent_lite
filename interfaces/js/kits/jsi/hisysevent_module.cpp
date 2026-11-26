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

#include "hisysevent_module.h"

#include <cstring>
#include <new>
#include <vector>

#include "hisysevent_c.h"

#include "hilog/log.h"
#include "jsi/jsi.h"
#include "securec.h"

#undef LOG_DOMAIN
#define LOG_DOMAIN 0xD002D08

#undef LOG_TAG
#define LOG_TAG "HISYSEVENT_JSI"

namespace OHOS {
namespace ACELite {
namespace {
constexpr size_t MAX_PARAM_CNT = 128; // align with native MAX_PARAM_NUMBER
constexpr int32_t DEFAULT_EVENT_TYPE = 1; // HISYSEVENT_FAULT

bool ParseParams(const JSIValue &eventInfo, std::vector<HiSysEventParam> &params,
    std::vector<char *> &ownedStrings, std::vector<void *> &ownedArrays)
{
    JSIValue paramObj = JSI::GetNamedProperty(eventInfo, "params");
    if (JSI::ValueIsUndefined(paramObj) || JSI::ValueIsNull(paramObj) || !JSI::ValueIsObject(paramObj)) {
        JSI::ReleaseValue(paramObj);
        return true;
    }
    JSIValue keys = JSI::GetObjectKeys(paramObj);
    uint32_t keyCnt = JSI::GetArrayLength(keys);
    if (keyCnt > MAX_PARAM_CNT) {
        HILOG_WARN(LOG_CORE, "write: too many params, only first %{public}zu will be written.", MAX_PARAM_CNT);
        keyCnt = MAX_PARAM_CNT;
    }
    for (uint32_t i = 0; i < keyCnt; ++i) {
        JSIValue key = JSI::GetPropertyByIndex(keys, i);
        char *keyStr = JSI::ValueToString(key);
        if (keyStr == nullptr || strlen(keyStr) == 0 ||
            strlen(keyStr) >= MAX_LENGTH_OF_PARAM_NAME) {
            HILOG_WARN(LOG_CORE, "write: invalid param name, discard.");
            JSI::ReleaseString(keyStr);
            JSI::ReleaseValue(key);
            continue;
        }
        JSIValue value = JSI::GetProperty(paramObj, key);
        HiSysEventParam param = {{0}};
        if (memcpy_s(param.name, sizeof(param.name), keyStr, strlen(keyStr)) != EOK) {
            HILOG_ERROR(LOG_CORE, "write: copy param name failed.");
            JSI::ReleaseString(keyStr);
            JSI::ReleaseValue(key);
            JSI::ReleaseValue(value);
            continue;
        }
        param.name[strlen(keyStr)] = '\0';
        param.t = HISYSEVENT_INVALID;
        param.arraySize = 0;
        if (JSI::ValueIsArray(value)) {
            uint32_t arrLen = JSI::GetArrayLength(value);
            if (arrLen == 0) {
                HILOG_WARN(LOG_CORE, "write: param %{public}s is an empty array, discard.", keyStr);
            } else {
                                JSIValue first = JSI::GetPropertyByIndex(value, 0);
                if (JSI::ValueIsBoolean(first)) {
                    bool *arr = new (std::nothrow) bool[arrLen];
                    if (arr == nullptr) {
                        HILOG_ERROR(LOG_CORE, "write: alloc bool array failed.");
                    } else {
                        for (uint32_t j = 0; j < arrLen; ++j) {
                            JSIValue elem = JSI::GetPropertyByIndex(value, j);
                            arr[j] = JSI::ValueToBoolean(elem);
                            JSI::ReleaseValue(elem);
                        }
                        param.t = HISYSEVENT_BOOL_ARRAY;
                        param.v.array = arr;
                        param.arraySize = arrLen;
                        ownedArrays.emplace_back(arr);
                    }
                } else if (JSI::ValueIsNumber(first)) {
                    double num = JSI::ValueToNumber(first);
                    int64_t *arr = new (std::nothrow) int64_t[arrLen];
                    if (arr == nullptr) {
                        HILOG_ERROR(LOG_CORE, "write: alloc number array failed.");
                    } else {
                        for (uint32_t j = 0; j < arrLen; ++j) {
                            JSIValue elem = JSI::GetPropertyByIndex(value, j);
                            arr[j] = static_cast<int64_t>(JSI::ValueToNumber(elem));
                            JSI::ReleaseValue(elem);
                        }
                        param.t = (num == static_cast<int64_t>(num)) ?
                            HISYSEVENT_INT64_ARRAY : HISYSEVENT_DOUBLE_ARRAY;
                        param.v.array = arr;
                        param.arraySize = arrLen;
                        ownedArrays.emplace_back(arr);
                    }
                                    } else if (JSI::ValueIsString(first)) {
                    char **arr = new (std::nothrow) char *[arrLen];
                    if (arr == nullptr) {
                        HILOG_ERROR(LOG_CORE, "write: alloc string array failed.");
                    } else {
                        bool allocOk = true;
                        for (uint32_t j = 0; j < arrLen; ++j) {
                            JSIValue elem = JSI::GetPropertyByIndex(value, j);
                            arr[j] = JSI::ValueToString(elem);
                            if (arr[j] == nullptr) {
                                allocOk = false;
                            }
                            JSI::ReleaseValue(elem);
                        }
                        if (!allocOk) {
                            HILOG_ERROR(LOG_CORE, "write: string array element is invalid.");
                            for (uint32_t j = 0; j < arrLen; ++j) {
                                JSI::ReleaseString(arr[j]);
                            }
                            delete[] arr;
                        } else {
                            param.t = HISYSEVENT_STRING_ARRAY;
                            param.v.array = arr;
                            param.arraySize = arrLen;
                            ownedArrays.emplace_back(arr);
                            for (uint32_t j = 0; j < arrLen; ++j) {
                                ownedStrings.emplace_back(arr[j]);
                            }
                        }
                    }
                } else {
                    HILOG_WARN(LOG_CORE, "write: unsupported array element type for %{public}s.", keyStr);
                }
                JSI::ReleaseValue(first);
            }
        } else if (JSI::ValueIsBoolean(value)) {
            param.t = HISYSEVENT_BOOL;
            param.v.b = JSI::ValueToBoolean(value);
                    } else if (JSI::ValueIsNumber(value)) {
            double num = JSI::ValueToNumber(value);
            if (num == static_cast<int64_t>(num)) {
                if (num >= 0) {
                    param.t = HISYSEVENT_UINT64;
                    param.v.ui64 = static_cast<uint64_t>(num);
                } else {
                    param.t = HISYSEVENT_INT64;
                    param.v.i64 = static_cast<int64_t>(num);
                }
            } else {
                param.t = HISYSEVENT_DOUBLE;
                param.v.d = num;
            }
        } else if (JSI::ValueIsString(value)) {
            char *str = JSI::ValueToString(value);
            if (str == nullptr) {
                HILOG_WARN(LOG_CORE, "write: string param %{public}s is invalid.", keyStr);
            } else {
                param.t = HISYSEVENT_STRING;
                param.v.s = str;
                ownedStrings.emplace_back(str);
            }
        } else {
            HILOG_WARN(LOG_CORE, "write: unsupported param type for %{public}s, discard.", keyStr);
        }
        if (param.t != HISYSEVENT_INVALID) {
            params.emplace_back(param);
        }
        JSI::ReleaseString(keyStr);
        JSI::ReleaseValue(key);
        JSI::ReleaseValue(value);
    }
    JSI::ReleaseValue(keys);
    JSI::ReleaseValue(paramObj);
    return true;
}
} // namespace

JSIValue HisyseventModule::Write(const JSIValue thisVal, const JSIValue *args, uint8_t argsNum)
{
    JSIValue undefValue = JSI::CreateUndefined();
    if ((args == nullptr) || (argsNum < 1) || JSI::ValueIsUndefined(args[0]) || JSI::ValueIsNull(args[0]) ||
        !JSI::ValueIsObject(args[0])) {
        HILOG_ERROR(LOG_CORE, "write: eventInfo is invalid.");
        return undefValue;
    }
    char *domain = JSI::GetStringProperty(args[0], "domain");
    if (domain == nullptr || strlen(domain) == 0) {
        HILOG_ERROR(LOG_CORE, "write: domain is empty.");
        JSI::ReleaseString(domain);
        return undefValue;
    }
    char *name = JSI::GetStringProperty(args[0], "name");
    if (name == nullptr || strlen(name) == 0) {
        HILOG_ERROR(LOG_CORE, "write: name is empty.");
        JSI::ReleaseString(domain);
        JSI::ReleaseString(name);
        return undefValue;
    }
    int32_t eventType = static_cast<int32_t>(JSI::GetNumberProperty(args[0], "eventType"));
    if (eventType < HISYSEVENT_FAULT || eventType > HISYSEVENT_BEHAVIOR) {
        eventType = DEFAULT_EVENT_TYPE;
    }
    std::vector<HiSysEventParam> params;
    std::vector<char *> ownedStrings;
    std::vector<void *> ownedArrays;
    ParseParams(args[0], params, ownedStrings, ownedArrays);
    int ret = HiSysEvent_Write(__FUNCTION__, __LINE__, domain, name,
        static_cast<HiSysEventEventType>(eventType), params.data(), params.size());
    HILOG_DEBUG(LOG_CORE, "write: domain=%{public}s, name=%{public}s, type=%{public}d, ret=%{public}d.",
        domain, name, eventType, ret);
    for (auto &str : ownedStrings) {
        JSI::ReleaseString(str);
    }
    for (auto &ptr : ownedArrays) {
        delete[] ptr;
    }
    JSI::ReleaseString(domain);
    JSI::ReleaseString(name);
    if (ret < 0) {
        HILOG_ERROR(LOG_CORE, "write: write failed, ret=%{public}d.", ret);
        return JSI::CreateNumber(static_cast<double>(ret));
    }
    return JSI::CreateNumber(0);
}

void InitHisyseventModule(JSIValue exports)
{
    HILOG_INFO(LOG_CORE, "InitHisyseventModule start");
    JSI::SetModuleAPI(exports, "write", HisyseventModule::Write);
    HILOG_INFO(LOG_CORE, "InitHisyseventModule end");
}
} // namespace ACELite
} // namespace OHOS