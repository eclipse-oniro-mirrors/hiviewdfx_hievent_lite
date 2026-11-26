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

#include "hisysevent_delegate.h"

#include <memory>

#include "hilog/log.h"
#include "hisysevent_callback_stub.h"
#include "query_argument.h"
#include "ret_code.h"
#include "samgr_lite.h"
#include "sys_event_service_proxy.h"

using namespace std;

#undef LOG_DOMAIN
#define LOG_DOMAIN 0xD002D08

#undef LOG_TAG
#define LOG_TAG "HISYSEVENT_DELEGATE"

namespace OHOS {
namespace HiviewDFX {

namespace {
const std::string SYS_EVENT_SERVICE = "SysEventService";
}

int32_t HiSysEventDelegate::AddListener(const std::shared_ptr<HiSysEventBaseListener> listener,
    const std::vector<ListenerRule>& rules)
{
    auto proxy = GetSysEventService();
    if (proxy == nullptr) {
        HILOG_ERROR(LOG_CORE, "Fail to get service.");
        return ERR_SYS_EVENT_SERVICE_NOT_FOUND;
    }
    std::vector<SysEventRule> eventRules;
    ConvertListenerRule(rules, eventRules);

    /* small设备：回调身份必须是客户端进程内的匿名接收stub（服务端通过
       SendRequest主动推送事件到该SvcIdentity），不能用服务端自身的
       SAMGR_GetRemoteIdentity，否则事件无法回推客户端。 */
    HiSysEventCallbackStub::GetInstance().AddListener(listener);
    if (!isListenerCallbackSet_) {
        listenerCallback_ = HiSysEventCallbackStub::GetInstance().GetSvcIdentity();
        isListenerCallbackSet_ = true;
    }

    SysEventServiceProxy serviceProxy(proxy);
    return serviceProxy.AddListener(eventRules, listenerCallback_);
}

int32_t HiSysEventDelegate::RemoveListener(const std::shared_ptr<HiSysEventBaseListener> listener)
{
    (void)listener;
    if (!isListenerCallbackSet_) {
        return ERR_LISTENER_NOT_EXIST;
    }
    HiSysEventCallbackStub::GetInstance().RemoveListener(listener);
    auto proxy = GetSysEventService();
    if (proxy == nullptr) {
        HILOG_ERROR(LOG_CORE, "Fail to get service.");
        return ERR_SYS_EVENT_SERVICE_NOT_FOUND;
    }
    SysEventServiceProxy serviceProxy(proxy);
    return serviceProxy.RemoveListener(listenerCallback_);
}

int32_t HiSysEventDelegate::Query(const struct QueryArg& arg,
    const std::vector<QueryRule>& rules,
    const std::shared_ptr<HiSysEventBaseQueryCallback> callback) const
{
    auto proxy = GetSysEventService();
    if (proxy == nullptr) {
        HILOG_ERROR(LOG_CORE, "Fail to get service.");
        return ERR_SYS_EVENT_SERVICE_NOT_FOUND;
    }

    std::vector<SysEventQueryRule> hospRules;
    ConvertQueryRule(rules, hospRules);

    /* small设备：查询结果由服务端异步回推到客户端匿名接收stub */
    HiSysEventCallbackStub::GetInstance().SetQueryCallback(callback);
    SvcIdentity queryCallback = HiSysEventCallbackStub::GetInstance().GetSvcIdentity();
    SysEventServiceProxy serviceProxy(proxy);
    QueryArgument queryArgument(arg.beginTime, arg.endTime, arg.maxEvents, arg.fromSeq, arg.toSeq);
    return serviceProxy.Query(queryArgument, hospRules, queryCallback);
}

void HiSysEventDelegate::ConvertListenerRule(const std::vector<ListenerRule>& rules,
    std::vector<SysEventRule>& sysRules) const
{
    for_each(rules.cbegin(), rules.cend(), [&sysRules](const ListenerRule& rule) {
        if (rule.GetTag().empty()) {
            sysRules.emplace_back(rule.GetDomain(), rule.GetEventName(), rule.GetRuleType(), rule.GetEventType());
        } else {
            sysRules.emplace_back(rule.GetTag(), rule.GetRuleType(), rule.GetEventType());
        }
    });
}

void HiSysEventDelegate::ConvertQueryRule(const std::vector<QueryRule>& rules,
    std::vector<SysEventQueryRule>& sysRules) const
{
    for_each(rules.cbegin(), rules.cend(), [&sysRules](const QueryRule &rule) {
        std::vector<std::string> events;
        auto eventList = rule.GetEventList();
        for_each(eventList.cbegin(), eventList.cend(), [&](const std::string &event) {
            events.push_back(event);
        });
        sysRules.emplace_back(rule.GetDomain(), events, rule.GetRuleType(), rule.GetEventType(), rule.GetCondition());
    });
}

void HiSysEventDelegate::BinderFunc()
{
    /* samgr_lite匿名接收stub（hisysevent_callback_stub）由IPC框架按cookie分发，
       无需额外binder工作线程，保持空实现以对齐standard接口面 */
}

IClientProxy* HiSysEventDelegate::GetSysEventService() const
{
    IUnknown* iUnknown = SAMGR_GetInstance()->GetDefaultFeatureApi(SYS_EVENT_SERVICE.c_str());
    if (iUnknown == nullptr) {
        return nullptr;
    }
    IClientProxy* proxy = nullptr;
    int ret = iUnknown->QueryInterface(iUnknown, CLIENT_PROXY_VER, reinterpret_cast<void**>(&proxy));
    if (ret != EC_SUCCESS || proxy == nullptr) {
        return nullptr;
    }
    return proxy;
}

} // namespace HiviewDFX
} // namespace OHOS
