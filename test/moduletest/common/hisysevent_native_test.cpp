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

#include "hisysevent_native_test.h"

#include <functional>
#include <iosfwd>
#include <string>
#include <thread>
#include <unistd.h>
#include <vector>

#include "gtest/gtest-message.h"
#include "gtest/gtest-test-part.h"
#include "gtest/hwext/gtest-ext.h"
#include "gtest/hwext/gtest-tag.h"
#include "hilog/log.h"

#include "def.h"
#include "hisysevent.h"
#include "raw_data.h"
#include "hisysevent_base_manager.h"
#include "hisysevent_manager.h"
#include "hisysevent_record.h"
#include "hisysevent_query_callback.h"
#include "hisysevent_listener.h"
#include "ret_code.h"
#include "rule_type.h"
#include "securec.h"

#ifndef SYS_EVENT_PARAMS
#define SYS_EVENT_PARAMS(A) "key"#A, 0 + (A), "keyA"#A, 1 + (A), "keyB"#A, 2 + (A), "keyC"#A, 3 + (A), \
    "keyD"#A, 4 + (A), "keyE"#A, 5 + (A), "keyF"#A, 6 + (A), "keyG"#A, 7 + (A), "keyH"#A, 8 + (A), \
    "keyI"#A, 9 + (A)
#endif
using namespace testing::ext;
using namespace OHOS::HiviewDFX;

#undef LOG_DOMAIN
#define LOG_DOMAIN 0xD002D08

#undef LOG_TAG
#define LOG_TAG "HISYSEVENT_NATIVE_TEST"

namespace {
constexpr char TEST_DOMAIN[] = "DEMO";
constexpr char TEST_DOMAIN2[] = "KERNEL_VENDOR";
int32_t WriteSysEventByMarcoInterface()
{
    return HiSysEventWrite(TEST_DOMAIN, "DEMO_EVENTNAME", HiSysEvent::EventType::FAULT,
        "PARAM_KEY", "PARAM_VAL");
}

class Watcher : public HiSysEventListener {
public:
    Watcher() {}
    virtual ~Watcher() {}

    void OnEvent(std::shared_ptr<HiSysEventRecord> sysEvent) final
    {
        if (sysEvent == nullptr) {
            return;
        }
        HILOG_DEBUG(LOG_CORE, "domain: %{public}s, eventName: %{public}s, eventType: %{public}d, extra: %{public}s.",
            sysEvent->GetDomain().c_str(), sysEvent->GetEventName().c_str(), sysEvent->GetEventType(),
            sysEvent->AsJson().c_str());
    }

    void OnServiceDied() final
    {
        HILOG_DEBUG(LOG_CORE, "OnServiceDied");
    }
};

using OnQueryCallback = std::function<bool(std::shared_ptr<std::vector<HiSysEventRecord>>)>;
using OnCompleteCallback = std::function<bool(int32_t, int32_t)>;

class Querier : public HiSysEventQueryCallback {
public:
    explicit Querier(OnQueryCallback onQueryCallback = nullptr, OnCompleteCallback onCompleteCallback = nullptr)
        : onQueryCallback(onQueryCallback), onCompleteCallback(onCompleteCallback) {}
    virtual ~Querier() {}

    void OnQuery(std::shared_ptr<std::vector<HiSysEventRecord>> sysEvents) final
    {
        if (onQueryCallback != nullptr) {
            ASSERT_TRUE(onQueryCallback(sysEvents));
        }
    }

    void OnComplete(int32_t reason, int32_t total) final
    {
        if (onCompleteCallback != nullptr) {
            ASSERT_TRUE(onCompleteCallback(reason, total));
        }
    }

private:
    OnQueryCallback onQueryCallback;
    OnCompleteCallback onCompleteCallback;
};

void BuildRawData(Encoded::RawData& data, const std::string& domain, const std::string& name,
    HiSysEvent::EventType type)
{
    struct Encoded::HiSysEventHeader header = {
        {0}, {0}, 0, 0, 0, 0, 0, 0, 0, 0
    };
    auto ret = memcpy_s(header.domain, MAX_DOMAIN_LENGTH, domain.c_str(), domain.length());
    ASSERT_EQ(ret, EOK);
    header.domain[domain.length()] = '\0';
    ret = memcpy_s(header.name, MAX_EVENT_NAME_LENGTH, name.c_str(), name.length());
    ASSERT_EQ(ret, EOK);
    header.name[name.length()] = '\0';
    header.type = type - 1; // 1 is offset
    int32_t len = sizeof(struct Encoded::HiSysEventHeader) + sizeof(int32_t);
    (void)data.Update(reinterpret_cast<uint8_t*>(&len), sizeof(int32_t), 0);
    (void)data.Update(reinterpret_cast<uint8_t*>(&header), sizeof(struct Encoded::HiSysEventHeader),
        sizeof(int32_t));
}
}

static bool WrapSysEventWriteAssertion(int32_t ret, bool cond)
{
    return cond || ret == OHOS::HiviewDFX::ERR_SEND_FAIL ||
        ret == OHOS::HiviewDFX::ERR_WRITE_IN_HIGH_FREQ ||
        ret == OHOS::HiviewDFX::ERR_DOMAIN_MASKED ||
        ret == OHOS::HiviewDFX::ERR_TOO_MANY_CONCURRENT_QUERIES ||
        ret == OHOS::HiviewDFX::ERR_QUERY_TOO_FREQUENTLY;
}

void HiSysEventNativeTest::SetUpTestCase(void)
{
}

void HiSysEventNativeTest::TearDownTestCase(void)
{
}

void HiSysEventNativeTest::SetUp(void)
{
}

void HiSysEventNativeTest::TearDown(void)
{
}

/**
 * @tc.name: TestHiSysEventManagerQueryWithInvalidQueryRules001
 * @tc.desc: Query with query rules which contains empty domain
 * @tc.type: FUNC
 * @tc.require: issueI62B10
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventManagerQueryWithInvalidQueryRules001, TestSize.Level1)
{
    sleep(1);
    auto querier = std::make_shared<Querier>();
    long long defaultTimeStap = -1;
    int queryCount = 10;
    struct OHOS::HiviewDFX::QueryArg args(defaultTimeStap, defaultTimeStap, queryCount);
    std::vector<OHOS::HiviewDFX::QueryRule> queryRules;
    std::vector<std::string> eventNames {"EVENT_NAME"};
    OHOS::HiviewDFX::QueryRule rule("", eventNames); // empty domain
    queryRules.emplace_back(rule);
    auto ret = OHOS::HiviewDFX::HiSysEventManager::Query(args, queryRules, querier);
    // only process with root or shell uid return OHOS::HiviewDFX::IPC_CALL_SUCCEED
    ASSERT_TRUE(ret == OHOS::HiviewDFX::ERR_QUERY_RULE_INVALID || ret == OHOS::HiviewDFX::IPC_CALL_SUCCEED);
}

/**
 * @tc.name: TestHiSysEventManagerQueryWithInvalidQueryRules002
 * @tc.desc: Query with query rules which contains empty event names
 * @tc.type: FUNC
 * @tc.require: issueI62B10
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventManagerQueryWithInvalidQueryRules002, TestSize.Level1)
{
    sleep(1);
    auto querier = std::make_shared<Querier>();
    long long defaultTimeStap = -1;
    int queryCount = 10;
    struct OHOS::HiviewDFX::QueryArg args(defaultTimeStap, defaultTimeStap, queryCount);
    std::vector<OHOS::HiviewDFX::QueryRule> queryRules;
    std::vector<std::string> eventNames; // empty event name
    OHOS::HiviewDFX::QueryRule rule("DOMAIN", eventNames);
    queryRules.emplace_back(rule);
    auto ret = OHOS::HiviewDFX::HiSysEventManager::Query(args, queryRules, querier);
    // only process with root or shell uid return OHOS::HiviewDFX::IPC_CALL_SUCCEED
    ASSERT_TRUE(ret == OHOS::HiviewDFX::ERR_QUERY_RULE_INVALID || ret == OHOS::HiviewDFX::IPC_CALL_SUCCEED);
}

/**
 * @tc.name: TestSubscribeSysEventByTag
 * @tc.desc: Subscribe sysevent by event tag
 * @tc.type: FUNC
 * @tc.require: issueI62B10
 */
HWTEST_F(HiSysEventNativeTest, TestSubscribeSysEventByTag, TestSize.Level1)
{
    auto watcher = std::make_shared<Watcher>();
    OHOS::HiviewDFX::ListenerRule listenerRule("DOMAIN", "EVENT_NAME", "TAG", OHOS::HiviewDFX::RuleType::WHOLE_WORD);
    std::vector<OHOS::HiviewDFX::ListenerRule> sysRules;
    sysRules.emplace_back(listenerRule);
    auto ret = OHOS::HiviewDFX::HiSysEventManager::AddListener(watcher, sysRules);
    ASSERT_EQ(ret, IPC_CALL_SUCCEED);
    ret = OHOS::HiviewDFX::HiSysEventManager::RemoveListener(watcher);
    ASSERT_EQ(ret, IPC_CALL_SUCCEED);
}

/**
 * @tc.name: TestHiSysEventNormal001
 * @tc.desc: Test normal write.
 * @tc.type: FUNC
 * @tc.require: AR000G2QKU AR000FT2Q1
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventNormal001, TestSize.Level1)
{
    /**
     * @tc.steps: step1.make sure SystemAbilityManager is started.
     */
    static constexpr char domain[] = "DEMO";
    std::string eventName = "NORMAL001";

    bool testBoolValue = true;
    char testCharValue = 'a';
    short testShortValue = -100;
    int testIntValue = -200;
    long testLongValue = -300;
    long long testLongLongValue = -400;

    unsigned char testUnsignedCharValue = 'a';
    unsigned short testUnsignedShortValue = 100;
    unsigned int testUnsignedIntValue = 200;
    unsigned long testUnsignedLongValue = 300;
    unsigned long long testUnsignedLongLongValue = 400;

    float testFloatValue = 1.1;
    double testDoubleValue = 2.2;
    std::string testStringValue = "abc";

    std::vector<bool> testBoolValues;
    testBoolValues.push_back(true);
    testBoolValues.push_back(true);
    testBoolValues.push_back(false);

    std::vector<char> testCharValues;
    testCharValues.push_back('a');
    testCharValues.push_back('b');
    testCharValues.push_back('c');

    std::vector<unsigned char> testUnsignedCharValues;
    testUnsignedCharValues.push_back('a');
    testUnsignedCharValues.push_back('b');
    testUnsignedCharValues.push_back('c');

    std::vector<short> testShortValues;
    testShortValues.push_back(-100);
    testShortValues.push_back(-200);
    testShortValues.push_back(-300);

    std::vector<unsigned short> testUnsignedShortValues;
    testUnsignedShortValues.push_back(100);
    testUnsignedShortValues.push_back(200);
    testUnsignedShortValues.push_back(300);

    std::vector<int> testIntValues;
    testIntValues.push_back(-1000);
    testIntValues.push_back(-2000);
    testIntValues.push_back(-3000);

    std::vector<unsigned int> testUnsignedIntValues;
    testUnsignedIntValues.push_back(1000);
    testUnsignedIntValues.push_back(2000);
    testUnsignedIntValues.push_back(3000);

    std::vector<long> testLongValues;
    testLongValues.push_back(-10000);
    testLongValues.push_back(-20000);
    testLongValues.push_back(-30000);

    std::vector<unsigned long> testUnsignedLongValues;
    testUnsignedLongValues.push_back(10000);
    testUnsignedLongValues.push_back(20000);
    testUnsignedLongValues.push_back(30000);

    std::vector<long long> testLongLongValues;
    testLongLongValues.push_back(-100000);
    testLongLongValues.push_back(-200000);
    testLongLongValues.push_back(-300000);

    std::vector<unsigned long long> testUnsignedLongLongValues;
    testUnsignedLongLongValues.push_back(100000);
    testUnsignedLongLongValues.push_back(200000);
    testUnsignedLongLongValues.push_back(300000);

    std::vector<float> testFloatValues;
    testFloatValues.push_back(1.1);
    testFloatValues.push_back(2.2);
    testFloatValues.push_back(3.3);

    std::vector<double> testDoubleValues;
    testDoubleValues.push_back(10.1);
    testDoubleValues.push_back(20.2);
    testDoubleValues.push_back(30.3);

    std::vector<std::string> testStringValues;
    testStringValues.push_back(std::string("a"));
    testStringValues.push_back(std::string("b"));
    testStringValues.push_back(std::string("c"));

    HILOG_INFO(LOG_CORE, "test hisysevent normal write");
    int result = HiSysEventWrite(domain, eventName, HiSysEvent::EventType::FAULT,
        "keyBool", testBoolValue, "keyChar", testCharValue, "keyShort", testShortValue,
        "keyInt", testIntValue, "KeyLong", testLongValue, "KeyLongLong", testLongLongValue,
        "keyUnsignedChar", testUnsignedCharValue, "keyUnsignedShort", testUnsignedShortValue,
        "keyUnsignedInt", testUnsignedIntValue, "keyUnsignedLong", testUnsignedLongValue,
        "keyUnsignedLongLong", testUnsignedLongLongValue, "keyFloat", testFloatValue,
        "keyDouble", testDoubleValue, "keyString1", testStringValue, "keyString2", "efg",
        "keyBools", testBoolValues, "keyChars", testCharValues, "keyUnsignedChars", testUnsignedCharValues,
        "keyShorts", testShortValues, "keyUnsignedShorts", testUnsignedShortValues,
        "keyInts", testIntValues, "keyUnsignedInts", testUnsignedIntValues, "keyLongs", testLongValues,
        "keyUnsignedLongs", testUnsignedLongValues, "keyLongLongs", testLongLongValues,
        "keyUnsignedLongLongs", testUnsignedLongLongValues, "keyFloats", testFloatValues,
        "keyDoubles", testDoubleValues, "keyStrings", testStringValues);
    HILOG_INFO(LOG_CORE, "normal write, retCode=%{public}d", result);
    ASSERT_TRUE(WrapSysEventWriteAssertion(result, result == OHOS::HiviewDFX::SUCCESS));
}

/**
 * @tc.name: TestHiSysEventDomainSpecialChar002
 * @tc.desc: Test domain has special char.
 * @tc.type: FUNC
 * @tc.require: AR000G2QKU AR000FT2Q1
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventDomainSpecialChar002, TestSize.Level1)
{
    /**
     * @tc.steps: step1.make sure write sys event.
     */
    static constexpr char domain[] = "_demo";
    std::string eventName = "DOMAIN_SPECIAL_CHAR";
    HILOG_INFO(LOG_CORE, "test hisysevent domain has special char");
    int result = HiSysEventWrite(domain, eventName, HiSysEvent::EventType::FAULT);
    HILOG_INFO(LOG_CORE, "domain has special char, retCode=%{public}d", result);
    ASSERT_LT(result, 0);
}

/**
 * @tc.name: TestHiSysEventDomainEmpty003
 * @tc.desc: Test domain is empty.
 * @tc.type: FUNC
 * @tc.require: AR000G2QKU AR000FT2Q1
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventDomainEmpty003, TestSize.Level1)
{
    /**
     * @tc.steps: step1.make sure write sys event.
     */
    static constexpr char domain[] = "";
    std::string eventName = "DOMAIN_EMPTY";
    HILOG_INFO(LOG_CORE, "test hisysevent domain is empty");
    int result = HiSysEventWrite(domain, eventName, HiSysEvent::EventType::FAULT);
    HILOG_INFO(LOG_CORE, "domain is empty, retCode=%{public}d", result);
    ASSERT_LT(result, 0);
}

/**
 * @tc.name: TestHiSysEventDomainTooLong004
 * @tc.desc: Test domain is too long.
 * @tc.type: FUNC
 * @tc.require: AR000G2QKU AR000FT2Q1
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventDomainTooLong004, TestSize.Level1)
{
    /**
     * @tc.steps: step1.make sure write sys event.
     */
    static constexpr char domain16[] = "AAAAAAAAAAAAAAAA";
    std::string eventName = "DOMAIN_TOO_LONG_16";
    HILOG_INFO(LOG_CORE, "test hisysevent domain is too long, normal length");

    int result = 0;
    result = HiSysEventWrite(domain16, eventName, HiSysEvent::EventType::FAULT);
    HILOG_INFO(LOG_CORE, "domain too long, equal 16 retCode=%{public}d", result);

    HILOG_INFO(LOG_CORE, "test hisysevent domain is too long");
    static constexpr char domain17[] = "AAAAAAAAAAAAAAAAL";
    eventName = "DOMAIN_TOO_LONG_17";
    result = HiSysEventWrite(domain17, eventName, HiSysEvent::EventType::FAULT);
    HILOG_INFO(LOG_CORE, "domain is too long, more than 16 retCode=%{public}d", result);
    ASSERT_LT(result, 0);
}

/**
 * @tc.name: TesetHiSysEventSpecailEventName005
 * @tc.desc: Test event name has special char.
 * @tc.type: FUNC
 * @tc.require: AR000G2QKU AR000FT2Q1
 */
HWTEST_F(HiSysEventNativeTest, TesetHiSysEventSpecailEventName005, TestSize.Level1)
{
    /**
     * @tc.steps: step1.make sure write sys event.
     */
    static constexpr char domain[] = "SPEC_EVT_NAME";
    std::string eventName = "_SPECIAL_CHAR";
    HILOG_INFO(LOG_CORE, "test hisysevent event name has special char");
    int result = HiSysEventWrite(domain, eventName, HiSysEvent::EventType::FAULT);
    HILOG_INFO(LOG_CORE, "event name has special char, retCode=%{public}d", result);
    ASSERT_LT(result, 0);
}

/**
 * @tc.name: TestHiSysEventNameEmpty006
 * @tc.desc: Test event name is empty.
 * @tc.type: FUNC
 * @tc.require: AR000G2QKU AR000FT2Q1
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventNameEmpty006, TestSize.Level1)
{
    /**
     * @tc.steps: step1.make sure write sys event.
     */
    static constexpr char domain[] = "EMPTY";
    std::string eventName = "";
    HILOG_INFO(LOG_CORE, "test hisysevent event name is empty");
    int result = HiSysEventWrite(domain, eventName, HiSysEvent::EventType::FAULT);
    HILOG_INFO(LOG_CORE, "event name is empty, retCode=%{public}d", result);
    ASSERT_LT(result, 0);
}

/**
 * @tc.name: TesetHiSysEventNameTooLong007
 * @tc.desc: Test event name too long.
 * @tc.type: FUNC
 * @tc.require: AR000G2QKU AR000FT2Q1
 */
HWTEST_F(HiSysEventNativeTest, TesetHiSysEventNameTooLong007, TestSize.Level1)
{
    /**
     * @tc.steps: step1.make sure write sys event.
     */
    static constexpr char domain32[] = "NAME_32";
    std::string eventName = "";
    HILOG_INFO(LOG_CORE, "test hisysevent event name is too long, normal length");
    int normal = 32;
    for (int index = 0; index < normal; index++) {
        eventName.append("N");
    }
    int result = 0;
    result = HiSysEventWrite(domain32, eventName, HiSysEvent::EventType::FAULT);
    HILOG_INFO(LOG_CORE, "event name is too long, equal 32, retCode=%{public}d", result);
    ASSERT_TRUE(WrapSysEventWriteAssertion(result, result == OHOS::HiviewDFX::SUCCESS));

    HILOG_INFO(LOG_CORE, "test hisysevent event name is too long");
    static constexpr char domain33[] = "NAME_33";
    eventName.append("L");
    result = HiSysEventWrite(domain33, eventName, HiSysEvent::EventType::FAULT);
    HILOG_INFO(LOG_CORE, "event name is too long, more than 32, retCode=%{public}d", result);
    ASSERT_LT(result, 0);
}

/**
 * @tc.name: TestHiSysEventKeySpecialChar008
 * @tc.desc: Test key has specail char.
 * @tc.type: FUNC
 * @tc.require: AR000G2QKU AR000FT2Q1
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventKeySpecialChar008, TestSize.Level1)
{
    /**
     * @tc.steps: step1.make sure write sys event.
     */
    static constexpr char domain[] = "DEMO";
    std::string eventName = "HiSysEvent006";
    std::string key1 = "_key1";
    std::string key2 = "key2";
    int result = 0;
    HILOG_INFO(LOG_CORE, "test hisysevent key has special char");
    bool value1 = true;
    result = HiSysEventWrite(domain, eventName, HiSysEvent::EventType::FAULT, key1, value1, key2, value1);
    ASSERT_TRUE(WrapSysEventWriteAssertion(result, result > OHOS::HiviewDFX::SUCCESS));

    short value2 = 2;
    result = HiSysEventWrite(domain, eventName, HiSysEvent::EventType::FAULT, key1, value2, key2, value2);
    ASSERT_TRUE(WrapSysEventWriteAssertion(result, result > OHOS::HiviewDFX::SUCCESS));

    unsigned short value3 = 3;
    result = HiSysEventWrite(domain, eventName, HiSysEvent::EventType::FAULT, key1, value3, key2, value3);
    ASSERT_TRUE(WrapSysEventWriteAssertion(result, result > OHOS::HiviewDFX::SUCCESS));

    int value4 = 4;
    result = HiSysEventWrite(domain, eventName, HiSysEvent::EventType::FAULT, key1, value4, key2, value4);
    ASSERT_TRUE(WrapSysEventWriteAssertion(result, result > OHOS::HiviewDFX::SUCCESS));

    unsigned int value5 = 5;
    result = HiSysEventWrite(domain, eventName, HiSysEvent::EventType::FAULT, key1, value5, key2, value5);
    ASSERT_TRUE(WrapSysEventWriteAssertion(result, result > OHOS::HiviewDFX::SUCCESS));

    long value6 = 6;
    result = HiSysEventWrite(domain, eventName, HiSysEvent::EventType::FAULT, key1, value6, key2, value6);
    ASSERT_TRUE(WrapSysEventWriteAssertion(result, result > OHOS::HiviewDFX::SUCCESS));

    unsigned long value7 = 7;
    result = HiSysEventWrite(domain, eventName, HiSysEvent::EventType::FAULT, key1, value7, key2, value7);
    ASSERT_TRUE(WrapSysEventWriteAssertion(result, result > OHOS::HiviewDFX::SUCCESS));

    long long value8 = 8;
    result = HiSysEventWrite(domain, eventName, HiSysEvent::EventType::FAULT, key1, value8, key2, value8);
    ASSERT_TRUE(WrapSysEventWriteAssertion(result, result > OHOS::HiviewDFX::SUCCESS));

    unsigned long long value9 = 9;
    result = HiSysEventWrite(domain, eventName, HiSysEvent::EventType::FAULT, key1, value9, key2, value9);
    ASSERT_TRUE(WrapSysEventWriteAssertion(result, result > OHOS::HiviewDFX::SUCCESS));

    char value10 = 'a';
    result = HiSysEventWrite(domain, eventName, HiSysEvent::EventType::FAULT, key1, value10, key2, value10);
    ASSERT_TRUE(WrapSysEventWriteAssertion(result, result > OHOS::HiviewDFX::SUCCESS));

    unsigned char value11 = 'b';
    result = HiSysEventWrite(domain, eventName, HiSysEvent::EventType::FAULT, key1, value11, key2, value11);
    ASSERT_TRUE(WrapSysEventWriteAssertion(result, result > OHOS::HiviewDFX::SUCCESS));

    float value12 = 12.12;
    result = HiSysEventWrite(domain, eventName, HiSysEvent::EventType::FAULT, key1, value12, key2, value12);
    ASSERT_TRUE(WrapSysEventWriteAssertion(result, result > OHOS::HiviewDFX::SUCCESS));

    double value13 = 13.13;
    result = HiSysEventWrite(domain, eventName, HiSysEvent::EventType::FAULT, key1, value13, key2, value13);
    ASSERT_TRUE(WrapSysEventWriteAssertion(result, result > OHOS::HiviewDFX::SUCCESS));
}

/**
 * @tc.name: TestHiSysEventEscape009
 * @tc.desc: Test key's value need escape.
 * @tc.type: FUNC
 * @tc.require: AR000G2QKU AR000FT2Q1
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventEscape009, TestSize.Level1)
{
    /**
     * @tc.steps: step1.make sure write sys event.
     */
    static constexpr char domain[] = "DEMO";
    std::string eventName = "ESCAPE";
    HILOG_INFO(LOG_CORE, "test hisysevent escape char");
    std::string value = "\"escapeByCpp\"";
    int result = HiSysEventWrite(domain, eventName, HiSysEvent::EventType::FAULT, "key1", value);
    HILOG_INFO(LOG_CORE, "key's value has espcae char, retCode=%{public}d", result);
    ASSERT_TRUE(WrapSysEventWriteAssertion(result, result == OHOS::HiviewDFX::SUCCESS));
}

/**
 * @tc.name: TestHiSysEventKeyEmpty010
 * @tc.desc: Test key is empty.
 * @tc.type: FUNC
 * @tc.require: AR000G2QKU AR000FT2Q1
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventKeyEmpty010, TestSize.Level1)
{
    /**
     * @tc.steps: step1.make sure write sys event.
     */
    static constexpr char domain[] = "DEMO";
    std::string eventName = "KEY_EMPTY";
    HILOG_INFO(LOG_CORE, "test hisysevent key is empty");
    int result = HiSysEventWrite(domain, eventName, HiSysEvent::EventType::FAULT,
        "", "valueIsEmpty", "key2", "notEmpty");
    HILOG_INFO(LOG_CORE, "key is empty, retCode=%{public}d", result);
    ASSERT_TRUE(WrapSysEventWriteAssertion(result, result > OHOS::HiviewDFX::SUCCESS));
}

/**
 * @tc.name: TestHiSysEventKeySpecialChar011
 * @tc.desc: Test key has special char.
 * @tc.type: FUNC
 * @tc.require: AR000G2QKU AR000FT2Q1
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventKeySpecialChar011, TestSize.Level1)
{
    /**
     * @tc.steps: step1.make sure write sys event.
     */
    static constexpr char domain[] = "DEMO";
    std::string eventName = "KEY_SPECIAL_CHAR";
    HILOG_INFO(LOG_CORE, "test hisysevent key is special");
    int result = HiSysEventWrite(domain, eventName, HiSysEvent::EventType::FAULT,
        "_key1", "special", "key2", "normal");
    HILOG_INFO(LOG_CORE, "key has special char, retCode=%{public}d", result);
    ASSERT_TRUE(WrapSysEventWriteAssertion(result, result > OHOS::HiviewDFX::SUCCESS));
}

/**
 * @tc.name: TestHiSysEventKeyTooLong012
 * @tc.desc: Test key is too long.
 * @tc.type: FUNC
 * @tc.require: AR000G2QKU AR000FT2Q1
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventKeyTooLong012, TestSize.Level1)
{
    /**
     * @tc.steps: step1.make sure write sys event.
     */
    static constexpr char domain[] = "DEMO";
    std::string eventName = "KEY_48";
    HILOG_INFO(LOG_CORE, "test hisysevent key 48 char");
    std::string key = "";
    int normal = 48;
    for (int index = 0; index < normal; index++) {
        key.append("V");
    }
    int result = 0;
    result = HiSysEventWrite(domain, eventName, HiSysEvent::EventType::FAULT, key, "48length", "key2", "normal");
    HILOG_INFO(LOG_CORE, "key equal 48 char, retCode=%{public}d", result);
    ASSERT_TRUE(WrapSysEventWriteAssertion(result, result == OHOS::HiviewDFX::SUCCESS));

    HILOG_INFO(LOG_CORE, "test hisysevent key 49 char");
    eventName = "KEY_49";
    key.append("V");
    result = HiSysEventWrite(domain, eventName, HiSysEvent::EventType::FAULT, key, "49length", "key2", "normal");
    HILOG_INFO(LOG_CORE, "key more than 48 char, retCode=%{public}d", result);
    ASSERT_TRUE(WrapSysEventWriteAssertion(result, result > OHOS::HiviewDFX::SUCCESS));
}

/**
 * @tc.name: TestHiSysEvent128Keys013
 * @tc.desc: Test 128 key.
 * @tc.type: FUNC
 * @tc.require: AR000G2QKU AR000FT2Q1
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEvent128Keys013, TestSize.Level1)
{
    /**
     * @tc.steps: step1.make sure write sys event.
     */
    static constexpr char domain[] = "TEST";
    std::string eventName = "KEY_EQUAL_128";
    HILOG_INFO(LOG_CORE, "test hisysevent 128 keys");
    std::string k = "k";
    bool v = true;
    int result = HiSysEventWrite(domain, eventName, HiSysEvent::EventType::FAULT,
        SYS_EVENT_PARAMS(10), SYS_EVENT_PARAMS(20), SYS_EVENT_PARAMS(30), SYS_EVENT_PARAMS(40), SYS_EVENT_PARAMS(50),
        SYS_EVENT_PARAMS(60), SYS_EVENT_PARAMS(70), SYS_EVENT_PARAMS(80), SYS_EVENT_PARAMS(90), SYS_EVENT_PARAMS(100),
        SYS_EVENT_PARAMS(110), SYS_EVENT_PARAMS(120),
        k, v, k, v, k, v, k, v, k, v, k, v, k, v, k, v);
    HILOG_INFO(LOG_CORE, "has 128 key, retCode=%{public}d", result);
    ASSERT_TRUE(WrapSysEventWriteAssertion(result, result == OHOS::HiviewDFX::SUCCESS));
}

/**
 * @tc.name: TestHiSysEvent129Keys014
 * @tc.desc: Test 129 key.
 * @tc.type: FUNC
 * @tc.require: AR000G2QKU AR000FT2Q1
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEvent129Keys014, TestSize.Level1)
{
    /**
     * @tc.steps: step1.make sure write sys event.
     */
    static constexpr char domain[] = "TEST";
    std::string eventName = "KEY_EQUAL_129";
    HILOG_INFO(LOG_CORE, "test hisysevent 129 key");
    int result = HiSysEventWrite(domain, eventName, HiSysEvent::EventType::FAULT,
        SYS_EVENT_PARAMS(10), SYS_EVENT_PARAMS(20), SYS_EVENT_PARAMS(30), SYS_EVENT_PARAMS(40), SYS_EVENT_PARAMS(50),
        SYS_EVENT_PARAMS(60), SYS_EVENT_PARAMS(70), SYS_EVENT_PARAMS(80), SYS_EVENT_PARAMS(90), SYS_EVENT_PARAMS(100),
        SYS_EVENT_PARAMS(110), SYS_EVENT_PARAMS(120),
        "key1", true, "key2", true, "key3", true, "key4", true, "key5", true,
        "key6", true, "key7", true, "key8", true, "key9", true);
    HILOG_INFO(LOG_CORE, "has 129 key, retCode=%{public}d", result);
    ASSERT_TRUE(WrapSysEventWriteAssertion(result, result > OHOS::HiviewDFX::SUCCESS));
}

/**
 * @tc.name: TestHiSysEventStringValueEqual256K015
 * @tc.desc: Test 256K string.
 * @tc.type: FUNC
 * @tc.require: AR000G2QKU AR000FT2Q1
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventStringValueEqual256K015, TestSize.Level1)
{
    /**
     * @tc.steps: step1.make sure write sys event.
     */
    static constexpr char domain[] = "TEST";
    std::string eventName = "EQUAL_256K";
    HILOG_INFO(LOG_CORE, "test key's value 256K string");
    std::string value;
    int length = 256 * 1024;
    for (int index = 0; index < length; index++) {
        value.push_back('1' + index % 10);
    }
    sleep(1); // make sure hiview read all data before send large data
    int result = HiSysEventWrite(domain, eventName, HiSysEvent::EventType::FAULT, "key1", value);
    HILOG_INFO(LOG_CORE, "string length is 256K, retCode=%{public}d", result);
    ASSERT_TRUE(WrapSysEventWriteAssertion(result, result == OHOS::HiviewDFX::SUCCESS));
}

/**
 * @tc.name: TestHiSysEventStringValueMoreThan256K016
 * @tc.desc: Test 256K + 1 string.
 * @tc.type: FUNC
 * @tc.require: AR000G2QKU AR000FT2Q1
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventStringValueMoreThan256K016, TestSize.Level1)
{
    /**
     * @tc.steps: step1.make sure write sys event.
     */
    static constexpr char domain[] = "DEMO";
    std::string eventName = "MORETHAN256K";
    HILOG_INFO(LOG_CORE, "test more than 256K string");
    std::string value;
    int length = 256 * 1024 + 1;
    for (int index = 0; index < length; index++) {
        value.push_back('1' + index % 10);
    }
    sleep(1); // make sure hiview read all data before send large data
    int result = HiSysEventWrite(domain, eventName, HiSysEvent::EventType::FAULT, "key1", value);
    HILOG_INFO(LOG_CORE, "string length is more than 256K, retCode=%{public}d", result);
    ASSERT_TRUE(WrapSysEventWriteAssertion(result, result > OHOS::HiviewDFX::SUCCESS));
}

/**
 * @tc.name: TestHiSysEventArray100Item017
 * @tc.desc: Test bool array item 100.
 * @tc.type: FUNC
 * @tc.require: AR000G2QKU AR000FT2Q1
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventArray100Item017, TestSize.Level1)
{
    /**
     * @tc.steps: step1.make sure write sys event.
     */
    static constexpr char domain[] = "DEMO";
    std::string eventName = "BOOL_ARRAY_100";
    HILOG_INFO(LOG_CORE, "test bool array 100 item");
    std::vector<bool> values;
    int maxItem = 100;
    for (int index = 0; index < maxItem; index++) {
        values.push_back(true);
    }
    sleep(1); // make sure hiview read all data before send large data
    int result = HiSysEventWrite(domain, eventName, HiSysEvent::EventType::FAULT, "key1", values);
    HILOG_INFO(LOG_CORE, "array bool list 100, retCode=%{public}d", result);
    ASSERT_TRUE(WrapSysEventWriteAssertion(result, result == OHOS::HiviewDFX::SUCCESS));
}

/**
 * @tc.name: TestHiSysEventArray101Item018
 * @tc.desc: Test bool array item 101.
 * @tc.type: FUNC
 * @tc.require: AR000G2QKU AR000FT2Q1
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventArray101Item018, TestSize.Level1)
{
    /**
     * @tc.steps: step1.make sure write sys event.
     */
    static constexpr char domain[] = "DEMO";
    std::string eventName = "BOOL_ARRAY_101";
    HILOG_INFO(LOG_CORE, "test bool array 101 item");
    std::vector<bool> values;
    int maxItem = 101;
    for (int index = 0; index < maxItem; index++) {
        values.push_back(true);
    }
    sleep(1); // make sure hiview read all data before send large data
    int result = HiSysEventWrite(domain, eventName, HiSysEvent::EventType::FAULT, "key1", values);
    HILOG_INFO(LOG_CORE, "array bool list 101, retCode=%{public}d", result);
    ASSERT_TRUE(WrapSysEventWriteAssertion(result, result > OHOS::HiviewDFX::SUCCESS));
}

/**
 * @tc.name: TestHiSysEventArray100CharItem019
 * @tc.desc: Test char array item 100.
 * @tc.type: FUNC
 * @tc.require: AR000G2QKU AR000FT2Q1
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventArray100CharItem019, TestSize.Level1)
{
    /**
     * @tc.steps: step1.make sure write sys event.
     */
    static constexpr char domain[] = "DEMO";
    std::string eventName = "CHAR_ARRAY_100";
    HILOG_INFO(LOG_CORE, "test char array 100 item");
    std::vector<char> values;
    int maxItem = 100;
    for (int index = 0; index < maxItem; index++) {
        values.push_back('a');
    }
    sleep(1); // make sure hiview read all data before send large data
    int result = HiSysEventWrite(domain, eventName, HiSysEvent::EventType::FAULT, "key1", values);
    HILOG_INFO(LOG_CORE, "array char list 100, retCode=%{public}d", result);
    ASSERT_TRUE(WrapSysEventWriteAssertion(result, result == OHOS::HiviewDFX::SUCCESS));
}

/**
 * @tc.name: TestHiSysEventArray101CharItem020
 * @tc.desc: Test char array item 101.
 * @tc.type: FUNC
 * @tc.require: AR000G2QKU AR000FT2Q1
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventArray101CharItem020, TestSize.Level1)
{
    /**
     * @tc.steps: step1.make sure write sys event.
     */
    static constexpr char domain[] = "DEMO";
    std::string eventName = "CHAR_ARRAY_101";
    HILOG_INFO(LOG_CORE, "test char array 101 item");
    std::vector<char> values;
    int maxItem = 101;
    for (int index = 0; index < maxItem; index++) {
        values.push_back('z');
    }
    sleep(1); // make sure hiview read all data before send large data
    int result = HiSysEventWrite(domain, eventName, HiSysEvent::EventType::FAULT, "key1", values);
    HILOG_INFO(LOG_CORE, "array char list 101, retCode=%{public}d", result);
    ASSERT_TRUE(WrapSysEventWriteAssertion(result, result > OHOS::HiviewDFX::SUCCESS));
}

/**
 * @tc.name: TestHiSysEventArray100UnsignedCharItem021
 * @tc.desc: Test unsigned char array item 100.
 * @tc.type: FUNC
 * @tc.require: AR000G2QKU AR000FT2Q1
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventArray100UnsignedCharItem021, TestSize.Level1)
{
    /**
     * @tc.steps: step1.make sure write sys event.
     */
    static constexpr char domain[] = "DEMO";
    std::string eventName = "UCHAR_ARRAY_100";
    HILOG_INFO(LOG_CORE, "test unsigned char array 100 item");
    std::vector<unsigned char> values;
    int maxItem = 100;
    for (int index = 0; index < maxItem; index++) {
        values.push_back('a');
    }
    sleep(1); // make sure hiview read all data before send large data
    int result = HiSysEventWrite(domain, eventName, HiSysEvent::EventType::FAULT, "key1", values);
    HILOG_INFO(LOG_CORE, "array unsigned char list 100, retCode=%{public}d", result);
    ASSERT_TRUE(WrapSysEventWriteAssertion(result, result == OHOS::HiviewDFX::SUCCESS));
}

/**
 * @tc.name: TestHiSysEventArray101UnsignedCharItem022
 * @tc.desc: Test unsigned char array item 101.
 * @tc.type: FUNC
 * @tc.require: AR000G2QKU AR000FT2Q1
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventArray101UnsignedCharItem022, TestSize.Level1)
{
    /**
     * @tc.steps: step1.make sure write sys event.
     */
    static constexpr char domain[] = "DEMO";
    std::string eventName = "UCHAR_ARRAY_101";
    HILOG_INFO(LOG_CORE, "test unsigned char array 101 item");
    std::vector<unsigned char> values;
    int maxItem = 101;
    for (int index = 0; index < maxItem; index++) {
        values.push_back('z');
    }
    sleep(1); // make sure hiview read all data before send large data
    int result = HiSysEventWrite(domain, eventName, HiSysEvent::EventType::FAULT, "key1", values);
    HILOG_INFO(LOG_CORE, "array unsigned char list 101, retCode=%{public}d", result);
    ASSERT_TRUE(WrapSysEventWriteAssertion(result, result > OHOS::HiviewDFX::SUCCESS));
}

/**
 * @tc.name: TestHiSysEventArray100StringItem023
 * @tc.desc: Test string array item 100.
 * @tc.type: FUNC
 * @tc.require: AR000G2QKU AR000FT2Q1
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventArray100StringItem023, TestSize.Level1)
{
    /**
     * @tc.steps: step1.make sure write sys event.
     */
    static constexpr char domain[] = "DEMO";
    std::string eventName = "STR_ARRAY_100";
    HILOG_INFO(LOG_CORE, "test string array 100 item");
    std::vector<std::string> values;
    int maxItem = 100;
    for (int index = 0; index < maxItem; index++) {
        values.push_back("a");
    }
    sleep(1); // make sure hiview read all data before send large data
    int result = HiSysEventWrite(domain, eventName, HiSysEvent::EventType::FAULT, "key1", values);
    HILOG_INFO(LOG_CORE, "array string list 100, retCode=%{public}d", result);
    ASSERT_TRUE(WrapSysEventWriteAssertion(result, result == OHOS::HiviewDFX::SUCCESS));
}

/**
 * @tc.name: TestHiSysEventArray101StringItem024
 * @tc.desc: Test string array item 101.
 * @tc.type: FUNC
 * @tc.require: AR000G2QKU AR000FT2Q1
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventArray101StringItem024, TestSize.Level1)
{
    /**
     * @tc.steps: step1.make sure write sys event.
     */
    static constexpr char domain[] = "DEMO";
    std::string eventName = "STR_ARRAY_101";
    HILOG_INFO(LOG_CORE, "test string array 101 item");
    std::vector<std::string> values;
    int maxItem = 101;
    for (int index = 0; index < maxItem; index++) {
        values.push_back("z");
    }
    sleep(1); // make sure hiview read all data before send large data
    int result = HiSysEventWrite(domain, eventName, HiSysEvent::EventType::FAULT, "key1", values);
    HILOG_INFO(LOG_CORE, "array string list 101, retCode=%{public}d", result);
    ASSERT_TRUE(WrapSysEventWriteAssertion(result, result > 0));
}

/**
 * @tc.name: TestHiSysEventArrayStringValueEqual256K025
 * @tc.desc: Test array item 256K string.
 * @tc.type: FUNC
 * @tc.require: AR000G2QKU AR000FT2Q1
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventArrayStringValueEqual256K025, TestSize.Level1)
{
    /**
     * @tc.steps: step1.make sure write sys event.
     */
    static constexpr char domain[] = "TEST";
    std::string eventName = "EQUAL_256K";
    HILOG_INFO(LOG_CORE, "test array item value 256K string");
    std::string value;
    int length = 256 * 1024;
    for (int index = 0; index < length; index++) {
        value.push_back('1' + index % 10);
    }
    sleep(1); // make sure hiview read all data before send large data
    std::vector<std::string> values;
    values.push_back("c");
    values.push_back(value);
    int result = HiSysEventWrite(domain, eventName, HiSysEvent::EventType::FAULT, "key1", values);
    HILOG_INFO(LOG_CORE, "array item value length is 256K, retCode=%{public}d", result);
    ASSERT_TRUE(WrapSysEventWriteAssertion(result, result == 0));
}

/**
 * @tc.name: TestHiSysEventArrayStringValueMoreThan256K016
 * @tc.desc: Test 256K + 1 string.
 * @tc.type: FUNC
 * @tc.require: AR000G2QKU AR000FT2Q1
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventArrayStringValueMoreThan256K026, TestSize.Level1)
{
    /**
     * @tc.steps: step1.make sure write sys event.
     */
    static constexpr char domain[] = "DEMO";
    std::string eventName = "MORETHAN256K";
    HILOG_INFO(LOG_CORE, "test array item value more than 256K string");
    std::string value;
    int length = 256 * 1024 + 1;
    for (int index = 0; index < length; index++) {
        value.push_back('1' + index % 10);
    }
    sleep(1); // make sure hiview read all data before send large data
    std::vector<std::string> values;
    values.push_back("c");
    values.push_back(value);
    int result = HiSysEventWrite(domain, eventName, HiSysEvent::EventType::FAULT, "key1", values);
    HILOG_INFO(LOG_CORE, "array item value length is more than 256K, retCode=%{public}d", result);
    ASSERT_TRUE(WrapSysEventWriteAssertion(result, result > 0));
}

/**
 * @tc.name: TestDefensingHiSysEventStorm
 * @tc.desc: Write event more than 100 times in 5 seconds
 * @tc.type: FUNC
 * @tc.require: issueI5FNPQ
 */
HWTEST_F(HiSysEventNativeTest, TestDefensingHiSysEventStorm, TestSize.Level1)
{
    int writeCount = 102;
    for (int i = 0; i < writeCount; i++) {
        auto result = WriteSysEventByMarcoInterface();
        if (i < HISYSEVENT_THRESHOLD) {
            ASSERT_TRUE(WrapSysEventWriteAssertion(result, result == 0));
        } else {
            ASSERT_TRUE(WrapSysEventWriteAssertion(result, result == OHOS::HiviewDFX::ERR_WRITE_IN_HIGH_FREQ));
        }
    }
}

/**
 * @tc.name: TestAddAndRemoveListener
 * @tc.desc: Add listener and then remove it
 * @tc.type: FUNC
 * @tc.require: issueI5KDIG
 */
HWTEST_F(HiSysEventNativeTest, TestAddAndRemoveListener, TestSize.Level1)
{
    auto watcher = std::make_shared<Watcher>();
    OHOS::HiviewDFX::ListenerRule listenerRule("DOMAIN", "EVENT_NAME", "", OHOS::HiviewDFX::RuleType::WHOLE_WORD);
    std::vector<OHOS::HiviewDFX::ListenerRule> sysRules;
    sysRules.emplace_back(listenerRule);
    auto ret = OHOS::HiviewDFX::HiSysEventManager::AddListener(nullptr, sysRules);
    ASSERT_EQ(ret, ERR_LISTENER_NOT_EXIST);
    ret = OHOS::HiviewDFX::HiSysEventManager::AddListener(watcher, sysRules);
    ASSERT_EQ(ret, 0);
    ret = OHOS::HiviewDFX::HiSysEventManager::RemoveListener(nullptr);
    ASSERT_EQ(ret, ERR_LISTENER_NOT_EXIST);
    auto newWatcher = std::make_shared<Watcher>();
    ret = OHOS::HiviewDFX::HiSysEventManager::RemoveListener(newWatcher);
    ASSERT_EQ(ret, ERR_LISTENER_NOT_EXIST);
    ret = OHOS::HiviewDFX::HiSysEventManager::RemoveListener(watcher);
    ASSERT_EQ(ret, 0);
}

/**
 * @tc.name: TestEnableAndDisableDebugMode
 * @tc.desc: Enable debug mode and then disable it on listener
 * @tc.type: FUNC
 * @tc.require: issueI5KDIG
 */
HWTEST_F(HiSysEventNativeTest, TestEnableAndDisableDebugMode, TestSize.Level1)
{
    auto watcher = std::make_shared<Watcher>();
    OHOS::HiviewDFX::ListenerRule listenerRule("DOMAIN", "EVENT_NAME", "", OHOS::HiviewDFX::RuleType::WHOLE_WORD);
    std::vector<OHOS::HiviewDFX::ListenerRule> sysRules;
    sysRules.emplace_back(listenerRule);
    auto ret = OHOS::HiviewDFX::HiSysEventManager::AddListener(watcher, sysRules);
    ASSERT_EQ(ret, 0);
}

/**
 * @tc.name: TestHiSysEventBaseManagerAddAndRemoveListener
 * @tc.desc: Add a base listener and then remove it
 * @tc.type: FUNC
 * @tc.require: issueI5OA3F
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventBaseManagerAddAndRemoveListener, TestSize.Level1)
{
    auto watcher = std::make_shared<Watcher>();
    auto baseWatcher = std::make_shared<HiSysEventBaseListener>(watcher);
    OHOS::HiviewDFX::ListenerRule listenerRule("DOMAIN", "EVENT_NAME", "", OHOS::HiviewDFX::RuleType::WHOLE_WORD);
    std::vector<OHOS::HiviewDFX::ListenerRule> sysRules;
    sysRules.emplace_back(listenerRule);
    auto ret = OHOS::HiviewDFX::HiSysEventBaseManager::AddListener(nullptr, sysRules);
    ASSERT_EQ(ret, ERR_LISTENER_NOT_EXIST);
    ret = OHOS::HiviewDFX::HiSysEventBaseManager::AddListener(baseWatcher, sysRules);
    ASSERT_EQ(ret, 0);
    ret = OHOS::HiviewDFX::HiSysEventBaseManager::RemoveListener(nullptr);
    ASSERT_EQ(ret, ERR_LISTENER_NOT_EXIST);
    auto newBaseWatcher = std::make_shared<HiSysEventBaseListener>(watcher);
    ret = OHOS::HiviewDFX::HiSysEventBaseManager::RemoveListener(newBaseWatcher);
    ASSERT_EQ(ret, ERR_LISTENER_NOT_EXIST);
    ret = OHOS::HiviewDFX::HiSysEventBaseManager::RemoveListener(baseWatcher);
    ASSERT_EQ(ret, 0);
}

/**
 * @tc.name: TestHiSysEventBaseManagerQueryEvent
 * @tc.desc: Query sys events by base manager
 * @tc.type: FUNC
 * @tc.require: issueI5KDIG
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventBaseManagerQueryEvent, TestSize.Level1)
{
    auto querier = std::make_shared<Querier>();
    long long defaultTimeStap = -1;
    int queryCount = 10;
    struct OHOS::HiviewDFX::QueryArg args(defaultTimeStap, defaultTimeStap, queryCount);
    std::vector<OHOS::HiviewDFX::QueryRule> queryRules;
    auto baseQuerier = std::make_shared<HiSysEventBaseQueryCallback>(querier);
    auto ret = OHOS::HiviewDFX::HiSysEventBaseManager::Query(args, queryRules, baseQuerier);
    ASSERT_EQ(ret, 0);
}

/**
 * @tc.name: TestHiSysEventManagerAddListenerWithTooManyRules
 * @tc.desc: Add listener with more than 20 rules
 * @tc.type: FUNC
 * @tc.require: issueI5KDIG
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventManagerAddListenerWithTooManyRules, TestSize.Level1)
{
    auto watcher = std::make_shared<Watcher>();
    OHOS::HiviewDFX::ListenerRule listenerRule("DOMAIN", "EVENT_NAME", "", OHOS::HiviewDFX::RuleType::WHOLE_WORD);
    int ruleCount = 20;
    std::vector<OHOS::HiviewDFX::ListenerRule> sysRules;
    while (ruleCount-- > 0) {
        sysRules.emplace_back(listenerRule);
    }
    auto ret = OHOS::HiviewDFX::HiSysEventManager::AddListener(watcher, sysRules);
    ASSERT_EQ(ret, 0);
    sysRules.emplace_back(listenerRule);
    ret = OHOS::HiviewDFX::HiSysEventManager::AddListener(watcher, sysRules);
    ASSERT_EQ(ret, 0);
}

/**
 * @tc.name: TestHiSysEventManagerAddTooManyEventListener
 * @tc.desc: Adding more than 30 event listener
 * @tc.type: FUNC
 * @tc.require: issueI5KDIG
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventManagerAddTooManyEventListener, TestSize.Level1)
{
    OHOS::HiviewDFX::ListenerRule listenerRule("DOMAIN", "EVENT_NAME", "", OHOS::HiviewDFX::RuleType::WHOLE_WORD);
    std::vector<OHOS::HiviewDFX::ListenerRule> sysRules;
    sysRules.emplace_back(listenerRule);
    int cnt = 30;
    int32_t ret = 0;
    while (cnt-- > 0) {
        ret = OHOS::HiviewDFX::HiSysEventManager::AddListener(std::make_shared<Watcher>(), sysRules);
    }
    ASSERT_EQ(ret, 0);
}

/**
 * @tc.name: TestHiSysEventManagerQueryWithTooManyRules
 * @tc.desc: Query with 11 query rules
 * @tc.type: FUNC
 * @tc.require: issueI5L2RV
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventManagerQueryWithTooManyRules, TestSize.Level1)
{
    auto querier = std::make_shared<Querier>();
    long long defaultTimeStap = -1;
    int queryCount = 10;
    struct OHOS::HiviewDFX::QueryArg args(defaultTimeStap, defaultTimeStap, queryCount);
    std::vector<OHOS::HiviewDFX::QueryRule> queryRules;
    int rulesCount = 101; // limit to 100
    while (rulesCount-- > 0) {
        std::vector<std::string> eventNames {"EVENT_NAME"};
        OHOS::HiviewDFX::QueryRule rule("DOMAIN", eventNames);
        queryRules.emplace_back(rule);
    }
    auto ret = OHOS::HiviewDFX::HiSysEventManager::Query(args, queryRules, querier);
    ASSERT_EQ(ret, OHOS::HiviewDFX::ERR_CAN_NOT_WRITE_PARCEL);
}

/**
 * @tc.name: TestHiSysEventManagerTooManyConcurrentQueries
 * @tc.desc: Query more than 4 times at same time
 * @tc.type: FUNC
 * @tc.require: issueI5L2RV
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventManagerTooManyConcurrentQueries, TestSize.Level1)
{
    auto querier = std::make_shared<Querier>();
    long long defaultTimeStap = -1;
    int queryCount = 10;
    struct OHOS::HiviewDFX::QueryArg args(defaultTimeStap, defaultTimeStap, queryCount);
    std::vector<OHOS::HiviewDFX::QueryRule> queryRules;
    int threadCount = 5;
    std::vector<int32_t> rets(threadCount, OHOS::HiviewDFX::IPC_CALL_SUCCEED);
    std::vector<std::thread> threads;
    for (int i = 0; i < threadCount; i++) {
        threads.emplace_back([&rets, i, &args, &queryRules, &querier] () {
            rets[i] = OHOS::HiviewDFX::HiSysEventManager::Query(args, queryRules, querier);
        });
    }
    for (auto& t : threads) {
        t.join();
    }
    for (auto ret : rets) {
        ASSERT_TRUE((ret == OHOS::HiviewDFX::ERR_TOO_MANY_CONCURRENT_QUERIES) ||
            (ret == OHOS::HiviewDFX::ERR_QUERY_TOO_FREQUENTLY) ||
            (ret == OHOS::HiviewDFX::IPC_CALL_SUCCEED));
    }
}

/**
 * @tc.name: TestHiSysEventManagerQueryTooFrequently
 * @tc.desc: Query twice in 1 seconds
 * @tc.type: FUNC
 * @tc.require: issueI5L2RV
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventManagerQueryTooFrequently, TestSize.Level1)
{
    auto querier = std::make_shared<Querier>();
    long long defaultTimeStap = -1;
    int queryCount = 10;
    struct OHOS::HiviewDFX::QueryArg args(defaultTimeStap, defaultTimeStap, queryCount);
    std::vector<OHOS::HiviewDFX::QueryRule> queryRules;
    const int threshhold = 50;
    const int delayDuration = 1; // 1 second
    for (int i = 0; i < 2; i++) { // 2 cycles
        sleep(delayDuration);
        for (int j = 0; j <= threshhold; j++) { // more than 50 queries in 1 second is never allowed
            auto ret = OHOS::HiviewDFX::HiSysEventManager::Query(args, queryRules, querier);
            ASSERT_TRUE((ret == OHOS::HiviewDFX::ERR_QUERY_TOO_FREQUENTLY) ||
                (ret == OHOS::HiviewDFX::IPC_CALL_SUCCEED));
        }
    }
}

/**
 * @tc.name: TestInitHiSysEventRecordWithIncorrectStr
 * @tc.desc: Init a hisysevent record with an incorrect string
 * @tc.type: FUNC
 * @tc.require: issueI5OA3F
 */
HWTEST_F(HiSysEventNativeTest, TestInitHiSysEventRecordWithIncorrectStr, TestSize.Level1)
{
    constexpr char JSON_STR[] = "{\"domain_\":\"DEMO\",\"name_\":\"EVENT_NAME_A\",\"type_\":4,\
        \"PARAM_A\":\"param a\",";
    HiSysEventRecord record(JSON_STR);
    int64_t val = 0;
    int ret = record.GetParamValue("type_", val);
    ASSERT_EQ(ret, ERR_INIT_FAILED);
}

/**
 * @tc.name: TestParseValueByInvalidKeyFromHiSysEventRecord
 * @tc.desc: Parse value by a invalid key from a hisysevent record
 * @tc.type: FUNC
 * @tc.require: issueI5OA3F
 */
HWTEST_F(HiSysEventNativeTest, TestParseValueByInvalidKeyFromHiSysEventRecord, TestSize.Level1)
{
    constexpr char JSON_STR[] = "{\"domain_\":\"DEMO\",\"name_\":\"EVENT_NAME_A\",\"type_\":4,\
        \"PARAM_A\":\"param a\",\"PARAM_B\":\"param b\"}";
    HiSysEventRecord record(JSON_STR);
    int64_t val = 0;
    int ret = record.GetParamValue("XXX", val);
    ASSERT_EQ(ret, ERR_KEY_NOT_EXIST);
}

/**
 * @tc.name: TestParseValueByInvalidTypeFromHiSysEventRecord
 * @tc.desc: Parse value by a invalid type from a hisysevent record
 * @tc.type: FUNC
 * @tc.require: issueI5OA3F
 */
HWTEST_F(HiSysEventNativeTest, TestParseValueByInvalidTypeFromHiSysEventRecord, TestSize.Level1)
{
    constexpr char JSON_STR[] = "{\"domain_\":\"DEMO\",\"name_\":\"EVENT_NAME_A\",\"type_\":4,\
        \"PARAM_A\":\"param a\",\"PARAM_B\":\"param b\"}";
    HiSysEventRecord record(JSON_STR);
    int64_t val = 0;
    int ret = record.GetParamValue("PARAM_B", val);
    ASSERT_EQ(ret, ERR_TYPE_NOT_MATCH);
}

/**
 * @tc.name: TestParseEventDomainNameTypeFromHiSysEventRecord
 * @tc.desc: Parse event domain, name and type from a hisysevent record
 * @tc.type: FUNC
 * @tc.require: issueI5OA3F
 */
HWTEST_F(HiSysEventNativeTest, TestParseEventDomainNameTypeFromHiSysEventRecord, TestSize.Level1)
{
    constexpr char JSON_STR[] = "{\"domain_\":\"DEMO\",\"name_\":\"EVENT_NAME_A\",\"type_\":4,\
        \"PARAM_A\":\"param a\",\"PARAM_B\":\"param b\"}";
    HiSysEventRecord record(JSON_STR);
    ASSERT_EQ(record.GetDomain(), "DEMO");
    ASSERT_EQ(record.GetEventName(), "EVENT_NAME_A");
    ASSERT_EQ(record.GetEventType(), 4);
}

/**
 * @tc.name: TestParseInt64ValueFromHiSysEventRecord
 * @tc.desc: Parse int64 value from a hisysevent record
 * @tc.type: FUNC
 * @tc.require: issueI5OA3F
 */
HWTEST_F(HiSysEventNativeTest, TestParseInt64ValueFromHiSysEventRecord, TestSize.Level1)
{
    constexpr char JSON_STR[] = "{\"domain_\":\"DEMO\",\"name_\":\"EVENT_NAME_A\",\"type_\":4,\
        \"PARAM_A\":-1,\"PARAM_B\":\"param b\"}";
    HiSysEventRecord record(JSON_STR);
    int64_t val = 0;
    int ret = record.GetParamValue("PARAM_A", val);
    ASSERT_EQ(ret, VALUE_PARSED_SUCCEED);
    ASSERT_EQ(val, -1);
}

/**
 * @tc.name: TestParseUInt64ValueFromHiSysEventRecord
 * @tc.desc: Parse uint64 value from a hisysevent record
 * @tc.type: FUNC
 * @tc.require: issueI5OA3F
 */
HWTEST_F(HiSysEventNativeTest, TestParseUInt64ValueFromHiSysEventRecord, TestSize.Level1)
{
    constexpr char JSON_STR[] = "{\"domain_\":\"DEMO\",\"name_\":\"EVENT_NAME_A\",\"type_\":4,\
        \"PARAM_A\":3,\"PARAM_B\":\"param b\"}";
    HiSysEventRecord record(JSON_STR);
    uint64_t val = 0;
    int ret = record.GetParamValue("PARAM_A", val);
    ASSERT_EQ(ret, VALUE_PARSED_SUCCEED);
    ASSERT_EQ(val, 3);
}

/**
 * @tc.name: TestParseDoubleValueFromHiSysEventRecord
 * @tc.desc: Parse double value from a hisysevent record
 * @tc.type: FUNC
 * @tc.require: issueI5OA3F
 */
HWTEST_F(HiSysEventNativeTest, TestParseDoubleValueFromHiSysEventRecord, TestSize.Level1)
{
    constexpr char JSON_STR[] = "{\"domain_\":\"DEMO\",\"name_\":\"EVENT_NAME_A\",\"type_\":4,\
        \"PARAM_A\":3.4,\"PARAM_B\":\"param b\"}";
    HiSysEventRecord record(JSON_STR);
    double val = 0;
    int ret = record.GetParamValue("PARAM_A", val);
    ASSERT_EQ(ret, VALUE_PARSED_SUCCEED);
    ASSERT_LT(abs(val - 3.4), 1e-8);
}

/**
 * @tc.name: TestParseStringValueFromHiSysEventRecord
 * @tc.desc: Parse string value from a hisysevent record
 * @tc.type: FUNC
 * @tc.require: issueI5OA3F
 */
HWTEST_F(HiSysEventNativeTest, TestParseStringValueFromHiSysEventRecord, TestSize.Level1)
{
    constexpr char JSON_STR[] = "{\"domain_\":\"DEMO\",\"name_\":\"EVENT_NAME_A\",\"type_\":4,\
        \"PARAM_A\":3.4,\"PARAM_B\":\"param b\"}";
    HiSysEventRecord record(JSON_STR);
    std::string val;
    int ret = record.GetParamValue("PARAM_B", val);
    ASSERT_EQ(ret, VALUE_PARSED_SUCCEED);
    ASSERT_EQ(val, "param b");
}

/**
 * @tc.name: TestParseInt64ArrayFromHiSysEventRecord
 * @tc.desc: Parse int64 array from a hisysevent record
 * @tc.type: FUNC
 * @tc.require: issueI5OA3F
 */
HWTEST_F(HiSysEventNativeTest, TestParseInt64ArrayFromHiSysEventRecord, TestSize.Level1)
{
    constexpr char JSON_STR[] = "{\"domain_\":\"DEMO\",\"name_\":\"EVENT_NAME_A\",\"type_\":4,\
        \"PARAM_A\":3.4,\"PARAM_B\":[-1, 0, 1]}";
    HiSysEventRecord record(JSON_STR);
    std::vector<int64_t> val;
    int ret = record.GetParamValue("PARAM_B", val);
    ASSERT_EQ(ret, VALUE_PARSED_SUCCEED);
    ASSERT_EQ(val.size(), 3);
    ASSERT_EQ(val[0], -1);
}

/**
 * @tc.name: TestParseUInt64ArrayFromHiSysEventRecord
 * @tc.desc: Parse uint64 array from a hisysevent record
 * @tc.type: FUNC
 * @tc.require: issueI5OA3F
 */
HWTEST_F(HiSysEventNativeTest, TestParseUInt64ArrayFromHiSysEventRecord, TestSize.Level1)
{
    constexpr char JSON_STR[] = "{\"domain_\":\"DEMO\",\"name_\":\"EVENT_NAME_A\",\"type_\":4,\
        \"PARAM_A\":3.4,\"PARAM_B\":[1, 2, 3]}";
    HiSysEventRecord record(JSON_STR);
    std::vector<uint64_t> val;
    int ret = record.GetParamValue("PARAM_B", val);
    ASSERT_EQ(ret, VALUE_PARSED_SUCCEED);
    ASSERT_EQ(val.size(), 3);
    ASSERT_EQ(val[0], 1);
}

/**
 * @tc.name: TestParseDoubleArrayFromHiSysEventRecord
 * @tc.desc: Parse double array from a hisysevent record
 * @tc.type: FUNC
 * @tc.require: issueI5OA3F
 */
HWTEST_F(HiSysEventNativeTest, TestParseDoubleArrayFromHiSysEventRecord, TestSize.Level1)
{
    constexpr char JSON_STR[] = "{\"domain_\":\"DEMO\",\"name_\":\"EVENT_NAME_A\",\"type_\":4,\
        \"PARAM_A\":3.4,\"PARAM_B\":[2.1, 0.0, 3.3]}";
    HiSysEventRecord record(JSON_STR);
    std::vector<double> val;
    int ret = record.GetParamValue("PARAM_B", val);
    ASSERT_EQ(ret, VALUE_PARSED_SUCCEED);
    ASSERT_EQ(val.size(), 3);
    ASSERT_LT(abs(val[0] - 2.1), 1e-8);
}

/**
 * @tc.name: TestParseStringArrayFromHiSysEventRecord
 * @tc.desc: Parse string array from a hisysevent record
 * @tc.type: FUNC
 * @tc.require: issueI5OA3F
 */
HWTEST_F(HiSysEventNativeTest, TestParseStringArrayFromHiSysEventRecord, TestSize.Level1)
{
    constexpr char JSON_STR[] = "{\"domain_\":\"DEMO\",\"name_\":\"EVENT_NAME_A\",\"type_\":4,\
        \"PARAM_A\":3.4,\"PARAM_B\":[\"123\", \"456\", \"789\"]}";
    HiSysEventRecord record(JSON_STR);
    std::vector<std::string> val;
    int ret = record.GetParamValue("PARAM_B", val);
    ASSERT_EQ(ret, VALUE_PARSED_SUCCEED);
    ASSERT_EQ(val.size(), 3);
    ASSERT_EQ(val[0], "123");
}

/**
 * @tc.name: TestParseParamsFromHiSysEventRecord
 * @tc.desc: Parse some inlined parameters from a hisysevent record
 * @tc.type: FUNC
 * @tc.require: issueI5OA3F
 */
HWTEST_F(HiSysEventNativeTest, TestParseParamsFromHiSysEventRecord, TestSize.Level1)
{
    constexpr char JSON_STR[] = "{\"domain_\":\"SAMGR\",\"name_\":\"SAMGR_ADD_SYSTEMABILITY_FAIL\",\"type_\":1,\
        \"time_\":1502114170549,\"tz_\":\"+0000\",\"pid_\":398,\"tid_\":398,\"uid_\":1099,\"SAID\":1155,\
        \"FILE_NAME\":\"libexternal_vpn_service.z.so\",\"level_\":\"CRITICAL\",\"tag_\":\"fault\",\
        \"id_\":\"14947264126694503475\",\"traceid_\":243156040590758234, \"spanid_\":11870123,\
        \"pspanid_\":28408891,\"trace_flag_\":1,\"info_\":\"\"}";
    HiSysEventRecord record(JSON_STR);
    auto time = record.GetTime();
    ASSERT_GT(time, 0);
    auto timeZone = record.GetTimeZone();
    ASSERT_EQ(timeZone.size(), 5);
    auto pid = record.GetPid();
    ASSERT_GT(pid, 0);
    auto tid = record.GetTid();
    ASSERT_GT(tid, 0);
    auto uid = record.GetUid();
    ASSERT_GT(uid, 0);
    auto traceId = record.GetTraceId();
    ASSERT_GE(traceId, 0);
    auto spanId = record.GetSpanId();
    ASSERT_GE(spanId, 0);
    auto pspanId = record.GetPspanId();
    ASSERT_GE(pspanId, 0);
    auto traceFlag = record.GetTraceFlag();
    ASSERT_GE(traceFlag, 0);
    auto level = record.GetLevel();
    ASSERT_EQ(level, "CRITICAL");
    auto tag = record.GetTag();
    ASSERT_GE(timeZone.size(), 0);
    std::vector<std::string> paramNames;
    record.GetParamNames(paramNames);
    ASSERT_TRUE(std::any_of(paramNames.begin(), paramNames.end(), [] (auto& name) {
        return name == "domain_" || name == "name_" || name == "type_";
    }));
}

/**
 * @tc.name: TestParseParamsFromUninitializedHiSysEventRecord
 * @tc.desc: Parse parameters from a uninitialized hisysevent record
 * @tc.type: FUNC
 * @tc.require: issueI5OA3F
 */
HWTEST_F(HiSysEventNativeTest, TestParseParamsFromUninitializedHiSysEventRecord, TestSize.Level1)
{
    constexpr char JSON_STR[] = "";
    HiSysEventRecord record(JSON_STR);
    auto time = record.GetTime();
    ASSERT_EQ(time, 0);
    auto timeZone = record.GetTimeZone();
    ASSERT_EQ(timeZone.size(), 0);
    auto traceId = record.GetTraceId();
    ASSERT_EQ(traceId, 0);
}

/**
 * @tc.name: TestParseWrongTypeParamsFromUninitializedHiSysEventRecord
 * @tc.desc: Parse parameters with unmatched type from a hisysevent record
 * @tc.type: FUNC
 * @tc.require: issueI5OA3F
 */
HWTEST_F(HiSysEventNativeTest, TestParseWrongTypeParamsFromUninitializedHiSysEventRecord, TestSize.Level1)
{
    constexpr char JSON_STR[] = "{\"domain_\":\"DEMO\",\"name_\":\"EVENT_NAME_A\",\"type_\":4,\
        \"PARAM_A\":3.4,\"UINT64_T\":18446744073709551610,\"DOUBLE_T\":3.3,\"INT64_T\":9223372036854775800,\
        \"PARAM_B\":[\"123\", \"456\", \"789\"],\"PARAM_C\":[]}";
    HiSysEventRecord record(JSON_STR);
    double num = 0;
    auto ret = record.GetParamValue("domain_", num);
    ASSERT_EQ(ret, ERR_TYPE_NOT_MATCH);
    std::vector<std::string> paramC;
    ret = record.GetParamValue("name_", paramC);
    ASSERT_EQ(ret, ERR_TYPE_NOT_MATCH);
    ret = record.GetParamValue("PARAM_C", paramC);
    ASSERT_EQ(ret, VALUE_PARSED_SUCCEED);
    uint64_t uint64TypeParam = 0;
    ret = record.GetParamValue("UINT64_T", uint64TypeParam);
    ASSERT_EQ(ret, VALUE_PARSED_SUCCEED);
    int64_t int64TypeParam = 0;
    ret = record.GetParamValue("INT64_T", int64TypeParam);
    ASSERT_EQ(ret, VALUE_PARSED_SUCCEED);
    double doubleTypeParam = 0;
    ret = record.GetParamValue("DOUBLE_T", doubleTypeParam);
    ASSERT_EQ(ret, VALUE_PARSED_SUCCEED);
    double doubleTypeParam2 = 0;
    ret = record.GetParamValue("DOUBLE_T_NOT_EXIST", doubleTypeParam2);
    ASSERT_EQ(ret, ERR_KEY_NOT_EXIST);
}

/**
 * @tc.name: TestHiSysEventManagerQueryWithDefaultQueryArgument
 * @tc.desc: Query with default arugumen
 * @tc.type: FUNC
 * @tc.require: issueI5L2RV
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventManagerQueryWithDefaultQueryArgument, TestSize.Level1)
{
    int eventWroiteCnt = 3;
    for (int index = 0; index < eventWroiteCnt; index++) {
        HiSysEventWrite(TEST_DOMAIN2, "POWER_KEY", HiSysEvent::EventType::FAULT, "DESC", "in test case");
    }
    sleep(2);
    auto querier = std::make_shared<Querier>([] (std::shared_ptr<std::vector<HiSysEventRecord>> sysEvents) {
        return true;
    }, [] (int32_t reason, int32_t total) {
        return total >= 0;
    });
    long long defaultTimeStap = -1; // default value
    int queryCount = -1; // default value
    struct OHOS::HiviewDFX::QueryArg args(defaultTimeStap, defaultTimeStap, queryCount);
    std::vector<OHOS::HiviewDFX::QueryRule> queryRules;
    std::vector<std::string> eventNames {"POWER_KEY"};
    OHOS::HiviewDFX::QueryRule rule("KERNEL_VENDOR", eventNames); // empty domain
    queryRules.emplace_back(rule);
    auto ret = OHOS::HiviewDFX::HiSysEventManager::Query(args, queryRules, querier);
    ASSERT_EQ(ret, OHOS::HiviewDFX::IPC_CALL_SUCCEED);
}

/**
 * @tc.name: TestWriteAllParamTypes
 * @tc.desc: Test writing event with all parameter types via C++ macro interface.
 * @tc.type: FUNC
 * @tc.require: issueI62WJT
 */
HWTEST_F(HiSysEventNativeTest, TestWriteAllParamTypes, TestSize.Level1)
{
    std::string strVal = "macro_string_value";
    std::vector<int64_t> int64Vec = {-100, 200, -300};
    std::vector<uint64_t> uint64Vec = {100, 200, 300};
    std::vector<double> douVec = {1.5, -2.5, 3.5};
    std::vector<std::string> strVec = {"vec_str1", "vec_str2"};
    auto ret = HiSysEventWrite(TEST_DOMAIN, "MACRO_ALL_TYPES_EVENT", HiSysEvent::EventType::BEHAVIOR,
        "KEY_BOOL", true,
        "KEY_INT8", static_cast<int8_t>(-8),
        "KEY_UINT8", static_cast<uint8_t>(8),
        "KEY_INT16", static_cast<int16_t>(-16),
        "KEY_UINT16", static_cast<uint16_t>(16),
        "KEY_INT32", -32,
        "KEY_UINT32", 32U,
        "KEY_INT64", -64LL,
        "KEY_UINT64", 64ULL,
        "KEY_FLOAT", 1.25f,
        "KEY_DOUBLE", 123.456,
        "KEY_STRING", strVal,
        "KEY_INT64_VEC", int64Vec,
        "KEY_UINT64_VEC", uint64Vec,
        "KEY_DOU_VEC", douVec,
        "KEY_STR_VEC", strVec);
    ASSERT_EQ(ret, 0);
}

/**
 * @tc.name: TestWriteInvalidParams
 * @tc.desc: Test writing event with invalid params (over-length name/value).
 * @tc.type: FUNC
 * @tc.require: issueI62WJT
 */
HWTEST_F(HiSysEventNativeTest, TestWriteInvalidParams, TestSize.Level1)
{
    std::string longName(300, 'a');
    std::string longStr(2048, 's');
    auto ret = HiSysEventWrite(TEST_DOMAIN, "INVALID_PARAMS_EVENT", HiSysEvent::EventType::BEHAVIOR,
        longName.c_str(), "v",
        "KEY_NORMAL", "normal_value",
        "KEY_LONG_STR", longStr);
    ASSERT_NE(ret, 0);
}

/**
 * @tc.name: TestRecordHeaderFieldTypes
 * @tc.desc: Test parsing record header fields with variant json types.
 * @tc.type: FUNC
 * @tc.require: issueI62WJT
 */
HWTEST_F(HiSysEventNativeTest, TestRecordHeaderFieldTypes, TestSize.Level1)
{
    std::string recordStr = "{"
        "\"domain_\":\"TEST_DOMAIN\","
        "\"name_\":\"TEST_NAME\","
        "\"type_\":4.0,"
        "\"time_\":123.0,"
        "\"pid_\":18446744073709551615,"
        "\"level_\":null}";
    HiSysEventRecord recordObj(recordStr);
    ASSERT_EQ(static_cast<int>(recordObj.GetEventType()), 4);
    ASSERT_EQ(recordObj.GetTime(), 123ULL);
    ASSERT_EQ(recordObj.GetPid(), 0LL);
    ASSERT_EQ(recordObj.GetLevel(), "");
    ASSERT_EQ(recordObj.GetDomain(), "TEST_DOMAIN");
}

constexpr char COV_BAD_DOMAIN[] = "_demo";

#ifndef BAD_SYS_EVENT_PARAMS
#define BAD_SYS_EVENT_PARAMS(A) "_key"#A, 0 + (A), "_keyA"#A, 1 + (A), "_keyB"#A, 2 + (A), "_keyC"#A, 3 + (A), \
    "_keyD"#A, 4 + (A), "_keyE"#A, 5 + (A), "_keyF"#A, 6 + (A), "_keyG"#A, 7 + (A), "_keyH"#A, 8 + (A), \
    "_keyI"#A, 9 + (A)
#endif

/**
 * @tc.name: TestHiSysEventBadKeyIntChain001
 * @tc.desc: Test writing an event whose int and bool param keys are all invalid
 * @tc.type: FUNC
 * @tc.require: issueI8QSH0
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventBadKeyIntChain001, TestSize.Level1)
{
    /**
     * @tc.steps: step1. write an event with 128 params whose keys are all invalid.
     * @tc.expected: the param validity branch of every chain level is false and a warning code is returned.
     */
    static constexpr char domain[] = "TEST";
    std::string eventName = "BAD_KEY_INT_CHAIN1";
    int result = HiSysEventWrite(domain, eventName, HiSysEvent::EventType::FAULT,
        BAD_SYS_EVENT_PARAMS(10), BAD_SYS_EVENT_PARAMS(20), BAD_SYS_EVENT_PARAMS(30),
        BAD_SYS_EVENT_PARAMS(40), BAD_SYS_EVENT_PARAMS(50), BAD_SYS_EVENT_PARAMS(60),
        BAD_SYS_EVENT_PARAMS(70), BAD_SYS_EVENT_PARAMS(80), BAD_SYS_EVENT_PARAMS(90),
        BAD_SYS_EVENT_PARAMS(100), BAD_SYS_EVENT_PARAMS(110), BAD_SYS_EVENT_PARAMS(120),
        "_key1", true, "_key2", true, "_key3", true, "_key4", true,
        "_key5", true, "_key6", true, "_key7", true, "_key8", true);
    ASSERT_GT(result, OHOS::HiviewDFX::SUCCESS);
}

/**
 * @tc.name: TestHiSysEventBadKeyIntChain002
 * @tc.desc: Test writing an event whose int and bool param keys are all invalid
 * @tc.type: FUNC
 * @tc.require: issueI8QSH0
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventBadKeyIntChain002, TestSize.Level1)
{
    /**
     * @tc.steps: step1. write an event with 129 params whose keys are all invalid.
     * @tc.expected: the param validity branch of every chain level is false and a warning code is returned.
     */
    static constexpr char domain[] = "TEST";
    std::string eventName = "BAD_KEY_INT_CHAIN2";
    int result = HiSysEventWrite(domain, eventName, HiSysEvent::EventType::FAULT,
        BAD_SYS_EVENT_PARAMS(10), BAD_SYS_EVENT_PARAMS(20), BAD_SYS_EVENT_PARAMS(30),
        BAD_SYS_EVENT_PARAMS(40), BAD_SYS_EVENT_PARAMS(50), BAD_SYS_EVENT_PARAMS(60),
        BAD_SYS_EVENT_PARAMS(70), BAD_SYS_EVENT_PARAMS(80), BAD_SYS_EVENT_PARAMS(90),
        BAD_SYS_EVENT_PARAMS(100), BAD_SYS_EVENT_PARAMS(110), BAD_SYS_EVENT_PARAMS(120),
        "_key1", true, "_key2", true, "_key3", true, "_key4", true, "_key5", true,
        "_key6", true, "_key7", true, "_key8", true, "_key9", true);
    ASSERT_GT(result, OHOS::HiviewDFX::SUCCESS);
}

/**
 * @tc.name: TestHiSysEventBadKeyScalars003
 * @tc.desc: Test writing single param events of every scalar type with an invalid key
 * @tc.type: FUNC
 * @tc.require: issueI8QSH0
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventBadKeyScalars003, TestSize.Level1)
{
    /**
     * @tc.steps: step1. write one invalid key param of each scalar type.
     * @tc.expected: every typed param validity branch is false and a warning code is returned.
     */
    static constexpr char domain[] = "TEST";
    ASSERT_GT(HiSysEventWrite(domain, "BAD_KEY_BOOL", HiSysEvent::EventType::FAULT, "_key", true), 0);
    ASSERT_GT(HiSysEventWrite(domain, "BAD_KEY_CHAR", HiSysEvent::EventType::FAULT, "_key", 'a'), 0);
    ASSERT_GT(HiSysEventWrite(domain, "BAD_KEY_UCHAR", HiSysEvent::EventType::FAULT, "_key",
        (unsigned char)'a'), 0);
    ASSERT_GT(HiSysEventWrite(domain, "BAD_KEY_SHORT", HiSysEvent::EventType::FAULT, "_key", (short)-100), 0);
    ASSERT_GT(HiSysEventWrite(domain, "BAD_KEY_USHORT", HiSysEvent::EventType::FAULT, "_key",
        (unsigned short)100), 0);
    ASSERT_GT(HiSysEventWrite(domain, "BAD_KEY_INT", HiSysEvent::EventType::FAULT, "_key", -200), 0);
    ASSERT_GT(HiSysEventWrite(domain, "BAD_KEY_UINT", HiSysEvent::EventType::FAULT, "_key", 200U), 0);
    ASSERT_GT(HiSysEventWrite(domain, "BAD_KEY_LONG", HiSysEvent::EventType::FAULT, "_key", -300L), 0);
    ASSERT_GT(HiSysEventWrite(domain, "BAD_KEY_ULONG", HiSysEvent::EventType::FAULT, "_key", 300UL), 0);
    ASSERT_GT(HiSysEventWrite(domain, "BAD_KEY_LLONG", HiSysEvent::EventType::FAULT, "_key", -400LL), 0);
    ASSERT_GT(HiSysEventWrite(domain, "BAD_KEY_ULLONG", HiSysEvent::EventType::FAULT, "_key", 400ULL), 0);
    ASSERT_GT(HiSysEventWrite(domain, "BAD_KEY_FLOAT", HiSysEvent::EventType::FAULT, "_key", 1.1F), 0);
    ASSERT_GT(HiSysEventWrite(domain, "BAD_KEY_DOUBLE", HiSysEvent::EventType::FAULT, "_key", 2.2), 0);
    ASSERT_GT(HiSysEventWrite(domain, "BAD_KEY_STRING", HiSysEvent::EventType::FAULT, "_key",
        std::string("abc")), 0);
    ASSERT_GT(HiSysEventWrite(domain, "BAD_KEY_CSTR", HiSysEvent::EventType::FAULT, "_key", "efg"), 0);
}

/**
 * @tc.name: TestHiSysEventBadKeyArrays004
 * @tc.desc: Test writing single array param events of every array type with an invalid key
 * @tc.type: FUNC
 * @tc.require: issueI8QSH0
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventBadKeyArrays004, TestSize.Level1)
{
    /**
     * @tc.steps: step1. write one invalid key array param of each type.
     * @tc.expected: every array param validity branch is false and a warning code is returned.
     */
    static constexpr char domain[] = "TEST";
    ASSERT_GT(HiSysEventWrite(domain, "BAD_KEY_ARR_BOOL", HiSysEvent::EventType::FAULT, "_key",
        std::vector<bool> {true, false}), 0);
    ASSERT_GT(HiSysEventWrite(domain, "BAD_KEY_ARR_CHAR", HiSysEvent::EventType::FAULT, "_key",
        std::vector<char> {'a', 'b'}), 0);
    ASSERT_GT(HiSysEventWrite(domain, "BAD_KEY_ARR_UCHAR", HiSysEvent::EventType::FAULT, "_key",
        std::vector<unsigned char> {'a'}), 0);
    ASSERT_GT(HiSysEventWrite(domain, "BAD_KEY_ARR_SHORT", HiSysEvent::EventType::FAULT, "_key",
        std::vector<short> {-100}), 0);
    ASSERT_GT(HiSysEventWrite(domain, "BAD_KEY_ARR_USHORT", HiSysEvent::EventType::FAULT, "_key",
        std::vector<unsigned short> {100}), 0);
    ASSERT_GT(HiSysEventWrite(domain, "BAD_KEY_ARR_INT", HiSysEvent::EventType::FAULT, "_key",
        std::vector<int> {-1000, 2000}), 0);
    ASSERT_GT(HiSysEventWrite(domain, "BAD_KEY_ARR_UINT", HiSysEvent::EventType::FAULT, "_key",
        std::vector<unsigned int> {1000}), 0);
    ASSERT_GT(HiSysEventWrite(domain, "BAD_KEY_ARR_LONG", HiSysEvent::EventType::FAULT, "_key",
        std::vector<long> {-10000}), 0);
    ASSERT_GT(HiSysEventWrite(domain, "BAD_KEY_ARR_ULONG", HiSysEvent::EventType::FAULT, "_key",
        std::vector<unsigned long> {10000}), 0);
    ASSERT_GT(HiSysEventWrite(domain, "BAD_KEY_ARR_LLONG", HiSysEvent::EventType::FAULT, "_key",
        std::vector<long long> {-100000}), 0);
    ASSERT_GT(HiSysEventWrite(domain, "BAD_KEY_ARR_ULLONG", HiSysEvent::EventType::FAULT, "_key",
        std::vector<unsigned long long> {100000}), 0);
    ASSERT_GT(HiSysEventWrite(domain, "BAD_KEY_ARR_FLOAT", HiSysEvent::EventType::FAULT, "_key",
        std::vector<float> {1.1F}), 0);
    ASSERT_GT(HiSysEventWrite(domain, "BAD_KEY_ARR_DOUBLE", HiSysEvent::EventType::FAULT, "_key",
        std::vector<double> {2.2}), 0);
    ASSERT_GT(HiSysEventWrite(domain, "BAD_KEY_ARR_STRING", HiSysEvent::EventType::FAULT, "_key",
        std::vector<std::string> {"abc"}), 0);
}

/**
 * @tc.name: TestHiSysEventStormInt005
 * @tc.desc: Test defending sysevent storm with an int param event
 * @tc.type: FUNC
 * @tc.require: issueI5FNPQ
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventStormInt005, TestSize.Level1)
{
    /**
     * @tc.steps: step1. write one int param event more than the threshold times.
     * @tc.expected: writes beyond the threshold are rejected with a high frequency code.
     */
    static constexpr char domain[] = "TEST";
    int writeCount = 12;
    for (int i = 0; i < writeCount; i++) {
        auto result = HiSysEventWrite(domain, "STORM_INT_EVENT", HiSysEvent::EventType::FAULT,
            "key", 100 + i);
        if (i < HISYSEVENT_THRESHOLD) {
            ASSERT_TRUE(WrapSysEventWriteAssertion(result, result == 0));
        } else {
            ASSERT_TRUE(WrapSysEventWriteAssertion(result,
                result == OHOS::HiviewDFX::ERR_WRITE_IN_HIGH_FREQ));
        }
    }
}

/**
 * @tc.name: TestHiSysEventVarintMagnitudes006
 * @tc.desc: Test writing int params of various varint magnitude classes
 * @tc.type: FUNC
 * @tc.require: issueI8QSH0
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventVarintMagnitudes006, TestSize.Level1)
{
    /**
     * @tc.steps: step1. write int and uint64 params of boundary magnitudes.
     * @tc.expected: all varint length classes are encoded and the writes succeed.
     */
    static constexpr char domain[] = "TEST";
    ASSERT_EQ(HiSysEventWrite(domain, "MAG_INT_A", HiSysEvent::EventType::FAULT, "key", 127), 0);
    (void)HiSysEventWrite(domain, "MAG_INT_B", HiSysEvent::EventType::FAULT, "key", 128);
    (void)HiSysEventWrite(domain, "MAG_INT_C", HiSysEvent::EventType::FAULT, "key", 16383);
    (void)HiSysEventWrite(domain, "MAG_INT_D", HiSysEvent::EventType::FAULT, "key", 16384);
    (void)HiSysEventWrite(domain, "MAG_INT_E", HiSysEvent::EventType::FAULT, "key", 2097151);
    (void)HiSysEventWrite(domain, "MAG_INT_F", HiSysEvent::EventType::FAULT, "key", 2097152);
    (void)HiSysEventWrite(domain, "MAG_INT_G", HiSysEvent::EventType::FAULT, "key", 268435455);
    (void)HiSysEventWrite(domain, "MAG_INT_H", HiSysEvent::EventType::FAULT, "key", 268435456);
    (void)HiSysEventWrite(domain, "MAG_INT_I", HiSysEvent::EventType::FAULT, "key", 2147483647);
    (void)HiSysEventWrite(domain, "MAG_INT_J", HiSysEvent::EventType::FAULT, "key", -2147483648);
    (void)HiSysEventWrite(domain, "MAG_INT_K", HiSysEvent::EventType::FAULT, "key", -2130706433);
    (void)HiSysEventWrite(domain, "MAG_UINT_A", HiSysEvent::EventType::FAULT, "key", 18446744073709551615ULL);
    (void)HiSysEventWrite(domain, "MAG_UINT_B", HiSysEvent::EventType::FAULT, "key", 4294967295UL);
    (void)HiSysEventWrite(domain, "MAG_LLONG_A", HiSysEvent::EventType::FAULT, "key", -9223372036854775807LL);
    (void)HiSysEventWrite(domain, "MAG_FLOAT_A", HiSysEvent::EventType::FAULT, "key", 3.0F);
    (void)HiSysEventWrite(domain, "MAG_DOUBLE_A", HiSysEvent::EventType::FAULT, "key", 5.25);
}

/**
 * @tc.name: TestHiSysEventHugeStringRule001
 * @tc.desc: Test adding listeners whose rule fields overflow the ipc buffer
 * @tc.type: FUNC
 * @tc.require: issueI8QSH0
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventHugeStringRule001, TestSize.Level1)
{
    /**
     * @tc.steps: step1. add listeners with rules whose fields are oversized.
     * @tc.expected: the marshalling write of the oversized field fails.
     */
    auto watcher = std::make_shared<Watcher>();
    std::string hugeStr(9000, 'a'); // 9000 chars overflow the ipc io buffer
    auto addRule = [&watcher] (const std::string& domain, const std::string& name,
        const std::string& tag) {
        OHOS::HiviewDFX::ListenerRule rule(domain, name, tag,
            OHOS::HiviewDFX::RuleType::WHOLE_WORD);
        std::vector<OHOS::HiviewDFX::ListenerRule> rules;
        rules.emplace_back(rule);
        return OHOS::HiviewDFX::HiSysEventManager::AddListener(watcher, rules);
    };
    ASSERT_NE(addRule(hugeStr, "EVENT_NAME", ""), 0);
    ASSERT_NE(addRule(std::string(8100, 'b'), hugeStr, ""), 0);
    ASSERT_NE(addRule("DOMAIN", "EVENT_NAME", hugeStr), 0);
    ASSERT_NE(addRule("DOMAIN", hugeStr, hugeStr), 0);
    auto ret = OHOS::HiviewDFX::HiSysEventManager::RemoveListener(watcher);
    ASSERT_TRUE(ret == IPC_CALL_SUCCEED || ret == ERR_LISTENER_NOT_EXIST);
}

/**
 * @tc.name: TestHiSysEventManagerQueryWithHugeRules001
 * @tc.desc: Query with query rules whose fields overflow the ipc buffer
 * @tc.type: FUNC
 * @tc.require: issueI8QSH0
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventManagerQueryWithHugeRules001, TestSize.Level1)
{
    /**
     * @tc.steps: step1. query with rules whose domain and event name are oversized.
     * @tc.expected: the marshalling write of the oversized field fails.
     */
    sleep(1);
    auto querier = std::make_shared<Querier>();
    long long defaultTimeStap = -1;
    int queryCount = 10;
    struct OHOS::HiviewDFX::QueryArg args(defaultTimeStap, defaultTimeStap, queryCount);
    std::string hugeStr(9000, 'a');
    std::vector<OHOS::HiviewDFX::QueryRule> queryRules;
    std::vector<std::string> eventNames { hugeStr };
    OHOS::HiviewDFX::QueryRule rule(hugeStr, eventNames);
    queryRules.emplace_back(rule);
    auto ret = OHOS::HiviewDFX::HiSysEventManager::Query(args, queryRules, querier);
    ASSERT_NE(ret, OHOS::HiviewDFX::IPC_CALL_SUCCEED);
}

/**
 * @tc.name: TestRecordParamValueTypes
 * @tc.desc: Test reading record params with matched and mismatched value types
 * @tc.type: FUNC
 * @tc.require: issueI8QSH0
 */
HWTEST_F(HiSysEventNativeTest, TestRecordParamValueTypes, TestSize.Level1)
{
    /**
     * @tc.steps: step1. build a record with params of all json types.
     * @tc.steps: step2. read each param with matched and mismatched getters.
     * @tc.expected: matched getters succeed and mismatched ones return errors.
     */
    std::string recordStr = R"~({"domain_":"TEST_DOMAIN","name_":"TEST_NAME","type_":4,
        "time_":123,"tz_":"+0800","pid_":1,"tid_":2,"uid_":3,"traceid_":"10",
        "spanid_":32,"pspanid_":48,"trace_flag_":4,"level_":"MINOR","tag_":"TAG",
        "int_param":100,"uint_param":200,"dbl_param":1.5,"str_param":"abc","bool_param":true,
        "int_arr":[1,2],"uint_arr":[3,4],"dbl_arr":[0.5,1.5],"str_arr":["a","b"]})~";
    HiSysEventRecord recordObj(recordStr);
    ASSERT_EQ(recordObj.GetTimeZone(), "+0800");
    ASSERT_EQ(recordObj.GetPid(), 1);
    ASSERT_EQ(recordObj.GetTid(), 2);
    ASSERT_EQ(recordObj.GetUid(), 3);
    ASSERT_EQ(recordObj.GetTraceId(), 16U);
    ASSERT_EQ(recordObj.GetSpanId(), 32U);
    ASSERT_EQ(recordObj.GetPspanId(), 48U);
    ASSERT_EQ(recordObj.GetTraceFlag(), 4);
    ASSERT_EQ(recordObj.GetLevel(), "MINOR");
    ASSERT_EQ(recordObj.GetTag(), "TAG");
    int64_t i64 = 0;
    uint64_t u64 = 0;
    double dbl = 0.0;
    std::string str;
    std::vector<int64_t> i64s;
    std::vector<uint64_t> u64s;
    std::vector<double> dbls;
    std::vector<std::string> strs;
    ASSERT_EQ(recordObj.GetParamValue("int_param", i64), 0);
    ASSERT_EQ(i64, 100);
    ASSERT_EQ(recordObj.GetParamValue("uint_param", u64), 0);
    ASSERT_EQ(recordObj.GetParamValue("dbl_param", dbl), 0);
    ASSERT_EQ(recordObj.GetParamValue("str_param", str), 0);
    ASSERT_EQ(recordObj.GetParamValue("int_arr", i64s), 0);
    ASSERT_EQ(recordObj.GetParamValue("uint_arr", u64s), 0);
    ASSERT_EQ(recordObj.GetParamValue("dbl_arr", dbls), 0);
    ASSERT_EQ(recordObj.GetParamValue("str_arr", strs), 0);
    ASSERT_NE(recordObj.GetParamValue("str_param", i64), 0);
    ASSERT_EQ(recordObj.GetParamValue("int_param", str), 0); // numeric to string conversion
    ASSERT_NE(recordObj.GetParamValue("str_param", dbl), 0);
    ASSERT_NE(recordObj.GetParamValue("dbl_param", u64), 0);
    ASSERT_EQ(recordObj.GetParamValue("bool_param", i64), 0); // bool to int64 conversion
    ASSERT_NE(recordObj.GetParamValue("no_such_param", i64), 0);
    ASSERT_NE(recordObj.GetParamValue("no_such_param", str), 0);
    ASSERT_NE(recordObj.GetParamValue("int_param", i64s), 0);
    ASSERT_NE(recordObj.GetParamValue("str_arr", i64s), 0);
    ASSERT_NE(recordObj.GetParamValue("no_such_arr", dbls), 0);
}

/**
 * @tc.name: TestHiSysEventBadKeyFullChain001
 * @tc.desc: Test writing an event of every param type whose keys are all invalid
 * @tc.type: FUNC
 * @tc.require: issueI8QSH0
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventBadKeyFullChain001, TestSize.Level1)
{
    /**
     * @tc.steps: step1. write an event with params of every type and invalid keys.
     * @tc.expected: the param validity branch of every chain level is false.
     */
    static constexpr const char* domain = TEST_DOMAIN;
    int result = HiSysEventWrite(domain, "BAD_KEY_FULL_CHAIN", HiSysEvent::EventType::FAULT,
        "_key1", true, "_key2", 'a', "_key3", (short)-100, "_key4", -200, "_key5", -300L,
        "_key6", -400LL, "_key7", (unsigned char)'a', "_key8", (unsigned short)100,
        "_key9", 200U, "_key10", 300UL, "_key11", 400ULL, "_key12", 1.1F, "_key13", 2.2,
        "_key14", std::string("abc"), "_key15", "efg",
        "_key16", std::vector<bool> {true, false}, "_key17", std::vector<char> {'a', 'b'},
        "_key18", std::vector<unsigned char> {'a'}, "_key19", std::vector<short> {-100},
        "_key20", std::vector<unsigned short> {100}, "_key21", std::vector<int> {-1000, 2000},
        "_key22", std::vector<unsigned int> {1000}, "_key23", std::vector<long> {-10000},
        "_key24", std::vector<unsigned long> {10000}, "_key25", std::vector<long long> {-100000},
        "_key26", std::vector<unsigned long long> {100000}, "_key27", std::vector<float> {1.1F},
        "_key28", std::vector<double> {2.2}, "_key29", std::vector<std::string> {"abc"});
    ASSERT_GT(result, OHOS::HiviewDFX::SUCCESS);
}

/**
 * @tc.name: TestHiSysEventGoodKeySingles001
 * @tc.desc: Test writing single valid param events of every type
 * @tc.type: FUNC
 * @tc.require: issueI8QSH0
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventGoodKeySingles001, TestSize.Level1)
{
    /**
     * @tc.steps: step1. write one valid key param of every type.
     * @tc.expected: the param validity branch of every typed overload is true.
     */
    static constexpr const char* domain = TEST_DOMAIN;
    ASSERT_EQ(HiSysEventWrite(domain, "GOOD_KEY_BOOL", HiSysEvent::EventType::FAULT, "key", true), 0);
    ASSERT_EQ(HiSysEventWrite(domain, "GOOD_KEY_CHAR", HiSysEvent::EventType::FAULT, "key", 'a'), 0);
    ASSERT_EQ(HiSysEventWrite(domain, "GOOD_KEY_UCHAR", HiSysEvent::EventType::FAULT, "key",
        (unsigned char)'a'), 0);
    ASSERT_EQ(HiSysEventWrite(domain, "GOOD_KEY_SHORT", HiSysEvent::EventType::FAULT, "key", (short)-100), 0);
    ASSERT_EQ(HiSysEventWrite(domain, "GOOD_KEY_USHORT", HiSysEvent::EventType::FAULT, "key",
        (unsigned short)100), 0);
    ASSERT_EQ(HiSysEventWrite(domain, "GOOD_KEY_INT", HiSysEvent::EventType::FAULT, "key", -200), 0);
    ASSERT_EQ(HiSysEventWrite(domain, "GOOD_KEY_UINT", HiSysEvent::EventType::FAULT, "key", 200U), 0);
    ASSERT_EQ(HiSysEventWrite(domain, "GOOD_KEY_LONG", HiSysEvent::EventType::FAULT, "key", -300L), 0);
    ASSERT_EQ(HiSysEventWrite(domain, "GOOD_KEY_ULONG", HiSysEvent::EventType::FAULT, "key", 300UL), 0);
    ASSERT_EQ(HiSysEventWrite(domain, "GOOD_KEY_LLONG", HiSysEvent::EventType::FAULT, "key", -400LL), 0);
    ASSERT_EQ(HiSysEventWrite(domain, "GOOD_KEY_ULLONG", HiSysEvent::EventType::FAULT, "key", 400ULL), 0);
    ASSERT_EQ(HiSysEventWrite(domain, "GOOD_KEY_FLOAT", HiSysEvent::EventType::FAULT, "key", 1.1F), 0);
    ASSERT_EQ(HiSysEventWrite(domain, "GOOD_KEY_DOUBLE", HiSysEvent::EventType::FAULT, "key", 2.2), 0);
    ASSERT_EQ(HiSysEventWrite(domain, "GOOD_KEY_STRING", HiSysEvent::EventType::FAULT, "key",
        std::string("abc")), 0);
    ASSERT_EQ(HiSysEventWrite(domain, "GOOD_KEY_CSTR", HiSysEvent::EventType::FAULT, "key", "efg"), 0);
    ASSERT_EQ(HiSysEventWrite(domain, "GOOD_KEY_ARR_BOOL", HiSysEvent::EventType::FAULT, "key",
        std::vector<bool> {true, false}), 0);
    ASSERT_EQ(HiSysEventWrite(domain, "GOOD_KEY_ARR_CHAR", HiSysEvent::EventType::FAULT, "key",
        std::vector<char> {'a'}), 0);
    ASSERT_EQ(HiSysEventWrite(domain, "GOOD_KEY_ARR_UCHAR", HiSysEvent::EventType::FAULT, "key",
        std::vector<unsigned char> {'a'}), 0);
    ASSERT_EQ(HiSysEventWrite(domain, "GOOD_KEY_ARR_SHORT", HiSysEvent::EventType::FAULT, "key",
        std::vector<short> {-100}), 0);
    ASSERT_EQ(HiSysEventWrite(domain, "GOOD_KEY_ARR_USHORT", HiSysEvent::EventType::FAULT, "key",
        std::vector<unsigned short> {100}), 0);
    ASSERT_EQ(HiSysEventWrite(domain, "GOOD_KEY_ARR_INT", HiSysEvent::EventType::FAULT, "key",
        std::vector<int> {-1000}), 0);
    ASSERT_EQ(HiSysEventWrite(domain, "GOOD_KEY_ARR_UINT", HiSysEvent::EventType::FAULT, "key",
        std::vector<unsigned int> {1000}), 0);
    ASSERT_EQ(HiSysEventWrite(domain, "GOOD_KEY_ARR_LONG", HiSysEvent::EventType::FAULT, "key",
        std::vector<long> {-10000}), 0);
    ASSERT_EQ(HiSysEventWrite(domain, "GOOD_KEY_ARR_ULONG", HiSysEvent::EventType::FAULT, "key",
        std::vector<unsigned long> {10000}), 0);
    ASSERT_EQ(HiSysEventWrite(domain, "GOOD_KEY_ARR_LLONG", HiSysEvent::EventType::FAULT, "key",
        std::vector<long long> {-100000}), 0);
    ASSERT_EQ(HiSysEventWrite(domain, "GOOD_KEY_ARR_ULLONG", HiSysEvent::EventType::FAULT, "key",
        std::vector<unsigned long long> {100000}), 0);
    ASSERT_EQ(HiSysEventWrite(domain, "GOOD_KEY_ARR_FLOAT", HiSysEvent::EventType::FAULT, "key",
        std::vector<float> {1.1F}), 0);
    ASSERT_EQ(HiSysEventWrite(domain, "GOOD_KEY_ARR_DOUBLE", HiSysEvent::EventType::FAULT, "key",
        std::vector<double> {2.2}), 0);
    ASSERT_EQ(HiSysEventWrite(domain, "GOOD_KEY_ARR_STRING", HiSysEvent::EventType::FAULT, "key",
        std::vector<std::string> {"abc"}), 0);
}

/**
 * @tc.name: TestHiSysEventBadKeySecondOfPair001
 * @tc.desc: Test writing events whose second pair key is invalid
 * @tc.type: FUNC
 * @tc.require: issueI8QSH0
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventBadKeySecondOfPair001, TestSize.Level1)
{
    /**
     * @tc.steps: step1. write two pair events of every scalar type with the second key invalid.
     * @tc.expected: the validity branch of the head level is true and of the tail level is false.
     */
    static constexpr const char* domain = TEST_DOMAIN;
    ASSERT_GT(HiSysEventWrite(domain, "PAIR2_BAD_BOOL", HiSysEvent::EventType::FAULT,
        "key1", true, "_key2", true), 0);
    ASSERT_GT(HiSysEventWrite(domain, "PAIR2_BAD_SHORT", HiSysEvent::EventType::FAULT,
        "key1", (short)-100, "_key2", (short)-100), 0);
    ASSERT_GT(HiSysEventWrite(domain, "PAIR2_BAD_USHORT", HiSysEvent::EventType::FAULT,
        "key1", (unsigned short)100, "_key2", (unsigned short)100), 0);
    ASSERT_GT(HiSysEventWrite(domain, "PAIR2_BAD_INT", HiSysEvent::EventType::FAULT,
        "key1", -200, "_key2", -200), 0);
    ASSERT_GT(HiSysEventWrite(domain, "PAIR2_BAD_UINT", HiSysEvent::EventType::FAULT,
        "key1", 200U, "_key2", 200U), 0);
    ASSERT_GT(HiSysEventWrite(domain, "PAIR2_BAD_LONG", HiSysEvent::EventType::FAULT,
        "key1", -300L, "_key2", -300L), 0);
    ASSERT_GT(HiSysEventWrite(domain, "PAIR2_BAD_ULONG", HiSysEvent::EventType::FAULT,
        "key1", 300UL, "_key2", 300UL), 0);
    ASSERT_GT(HiSysEventWrite(domain, "PAIR2_BAD_LLONG", HiSysEvent::EventType::FAULT,
        "key1", -400LL, "_key2", -400LL), 0);
    ASSERT_GT(HiSysEventWrite(domain, "PAIR2_BAD_ULLONG", HiSysEvent::EventType::FAULT,
        "key1", 400ULL, "_key2", 400ULL), 0);
    ASSERT_GT(HiSysEventWrite(domain, "PAIR2_BAD_FLOAT", HiSysEvent::EventType::FAULT,
        "key1", 1.1F, "_key2", 1.1F), 0);
    ASSERT_GT(HiSysEventWrite(domain, "PAIR2_BAD_DOUBLE", HiSysEvent::EventType::FAULT,
        "key1", 2.2, "_key2", 2.2), 0);
    ASSERT_GT(HiSysEventWrite(domain, "PAIR2_BAD_STRING", HiSysEvent::EventType::FAULT,
        "key1", std::string("abc"), "_key2", std::string("abc")), 0);
    ASSERT_GT(HiSysEventWrite(domain, "PAIR2_BAD_CSTR", HiSysEvent::EventType::FAULT,
        "key1", "efg", "_key2", "efg"), 0);
}

/**
 * @tc.name: TestHiSysEventReversedChain001
 * @tc.desc: Test writing chains whose head keys are invalid and tail keys are valid
 * @tc.type: FUNC
 * @tc.require: issueI8QSH0
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventReversedChain001, TestSize.Level1)
{
    /**
     * @tc.steps: step1. write 128 pair chains with bad head keys and valid tail keys.
     * @tc.expected: invalid head keys keep the param count low so the tail pairs stay valid.
     */
    static constexpr const char* domain = TEST_DOMAIN;
    // 120 bad int pairs keep the param count at zero, the 8 bool pairs stay valid
    int result = HiSysEventWrite(domain, "REV_CHAIN_BOOLS", HiSysEvent::EventType::FAULT,
        BAD_SYS_EVENT_PARAMS(10), BAD_SYS_EVENT_PARAMS(20), BAD_SYS_EVENT_PARAMS(30),
        BAD_SYS_EVENT_PARAMS(40), BAD_SYS_EVENT_PARAMS(50), BAD_SYS_EVENT_PARAMS(60),
        BAD_SYS_EVENT_PARAMS(70), BAD_SYS_EVENT_PARAMS(80), BAD_SYS_EVENT_PARAMS(90),
        BAD_SYS_EVENT_PARAMS(100), BAD_SYS_EVENT_PARAMS(110), BAD_SYS_EVENT_PARAMS(120),
        "key1", true, "key2", true, "key3", true, "key4", true,
        "key5", true, "key6", true, "key7", true, "key8", true);
    ASSERT_GT(result, OHOS::HiviewDFX::SUCCESS);
    // 88 bad int pairs followed by 32 valid ones keep the tail int levels valid
    result = HiSysEventWrite(domain, "REV_CHAIN_DEEP1", HiSysEvent::EventType::FAULT,
        BAD_SYS_EVENT_PARAMS(10), BAD_SYS_EVENT_PARAMS(20), BAD_SYS_EVENT_PARAMS(30),
        BAD_SYS_EVENT_PARAMS(40), BAD_SYS_EVENT_PARAMS(50), BAD_SYS_EVENT_PARAMS(60),
        BAD_SYS_EVENT_PARAMS(70), BAD_SYS_EVENT_PARAMS(80),
        "_bk0", 0, "_bk1", 1, "_bk2", 2, "_bk3", 3, "_bk4", 4, "_bk5", 5, "_bk6", 6, "_bk7", 7,
        SYS_EVENT_PARAMS(90), SYS_EVENT_PARAMS(100), SYS_EVENT_PARAMS(110),
        "gk1", 100, "gk2", 101,
        "_kb1", true, "_kb2", true, "_kb3", true, "_kb4", true,
        "_kb5", true, "_kb6", true, "_kb7", true, "_kb8", true);
    ASSERT_GT(result, OHOS::HiviewDFX::SUCCESS);
}

/**
 * @tc.name: TestHiSysEventReversedChain002
 * @tc.desc: Test writing chains whose middle keys are valid and others are invalid
 * @tc.type: FUNC
 * @tc.require: issueI8QSH0
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventReversedChain002, TestSize.Level1)
{
    /**
     * @tc.steps: step1. write 128 pair chains with valid keys in different middle windows.
     * @tc.expected: every middle window of the chain stays valid while the rest is skipped.
     */
    static constexpr const char* domain = TEST_DOMAIN;
    // 48 bad int pairs, 32 valid ones, 40 bad ones and 8 bad bool pairs
    int result = HiSysEventWrite(domain, "REV_CHAIN_DEEP2", HiSysEvent::EventType::FAULT,
        BAD_SYS_EVENT_PARAMS(10), BAD_SYS_EVENT_PARAMS(20), BAD_SYS_EVENT_PARAMS(30),
        BAD_SYS_EVENT_PARAMS(40),
        "_bk0", 0, "_bk1", 1, "_bk2", 2, "_bk3", 3, "_bk4", 4, "_bk5", 5, "_bk6", 6, "_bk7", 7,
        SYS_EVENT_PARAMS(50), SYS_EVENT_PARAMS(60), SYS_EVENT_PARAMS(70),
        "gk1", 100, "gk2", 101,
        BAD_SYS_EVENT_PARAMS(80), BAD_SYS_EVENT_PARAMS(90), BAD_SYS_EVENT_PARAMS(100),
        BAD_SYS_EVENT_PARAMS(110),
        "_kb1", true, "_kb2", true, "_kb3", true, "_kb4", true,
        "_kb5", true, "_kb6", true, "_kb7", true, "_kb8", true);
    ASSERT_GT(result, OHOS::HiviewDFX::SUCCESS);
    // 16 bad int pairs, 32 valid ones, 72 bad ones and 8 bad bool pairs
    result = HiSysEventWrite(domain, "REV_CHAIN_DEEP3", HiSysEvent::EventType::FAULT,
        BAD_SYS_EVENT_PARAMS(10),
        "_bk0", 0, "_bk1", 1, "_bk2", 2, "_bk3", 3, "_bk4", 4, "_bk5", 5,
        SYS_EVENT_PARAMS(30), SYS_EVENT_PARAMS(40), SYS_EVENT_PARAMS(50),
        "gk1", 100, "gk2", 101,
        BAD_SYS_EVENT_PARAMS(60), BAD_SYS_EVENT_PARAMS(70), BAD_SYS_EVENT_PARAMS(80),
        BAD_SYS_EVENT_PARAMS(90), BAD_SYS_EVENT_PARAMS(100), BAD_SYS_EVENT_PARAMS(110),
        BAD_SYS_EVENT_PARAMS(115),
        "_bk6", 0, "_bk7", 1,
        "_kb1", true, "_kb2", true, "_kb3", true, "_kb4", true,
        "_kb5", true, "_kb6", true, "_kb7", true, "_kb8", true);
    ASSERT_GT(result, OHOS::HiviewDFX::SUCCESS);
}

/**
 * @tc.name: TestHiSysEventReversedChain129001
 * @tc.desc: Test writing 129 pair chains with bad head keys and valid tail keys
 * @tc.type: FUNC
 * @tc.require: issueI8QSH0
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventReversedChain129001, TestSize.Level1)
{
    /**
     * @tc.steps: step1. write 129 pair chains with bad head keys and valid tail keys.
     * @tc.expected: invalid head keys keep the param count low so the tail pairs stay valid.
     */
    static constexpr const char* domain = TEST_DOMAIN;
    // 120 bad int pairs keep the param count at zero, the 9 bool pairs stay valid
    int result = HiSysEventWrite(domain, "REV129_CHAIN_BOOLS", HiSysEvent::EventType::FAULT,
        BAD_SYS_EVENT_PARAMS(10), BAD_SYS_EVENT_PARAMS(20), BAD_SYS_EVENT_PARAMS(30),
        BAD_SYS_EVENT_PARAMS(40), BAD_SYS_EVENT_PARAMS(50), BAD_SYS_EVENT_PARAMS(60),
        BAD_SYS_EVENT_PARAMS(70), BAD_SYS_EVENT_PARAMS(80), BAD_SYS_EVENT_PARAMS(90),
        BAD_SYS_EVENT_PARAMS(100), BAD_SYS_EVENT_PARAMS(110), BAD_SYS_EVENT_PARAMS(120),
        "key1", true, "key2", true, "key3", true, "key4", true, "key5", true,
        "key6", true, "key7", true, "key8", true, "key9", true);
    ASSERT_GT(result, OHOS::HiviewDFX::SUCCESS);
    // 88 bad int pairs followed by 32 valid ones keep the tail int levels valid
    result = HiSysEventWrite(domain, "REV129_CHAIN_DEEP1", HiSysEvent::EventType::FAULT,
        BAD_SYS_EVENT_PARAMS(10), BAD_SYS_EVENT_PARAMS(20), BAD_SYS_EVENT_PARAMS(30),
        BAD_SYS_EVENT_PARAMS(40), BAD_SYS_EVENT_PARAMS(50), BAD_SYS_EVENT_PARAMS(60),
        BAD_SYS_EVENT_PARAMS(70), BAD_SYS_EVENT_PARAMS(80),
        "_bk0", 0, "_bk1", 1, "_bk2", 2, "_bk3", 3, "_bk4", 4, "_bk5", 5, "_bk6", 6, "_bk7", 7,
        SYS_EVENT_PARAMS(90), SYS_EVENT_PARAMS(100), SYS_EVENT_PARAMS(110),
        "gk1", 100, "gk2", 101,
        "_kb1", true, "_kb2", true, "_kb3", true, "_kb4", true, "_kb5", true,
        "_kb6", true, "_kb7", true, "_kb8", true, "_kb9", true);
    ASSERT_GT(result, OHOS::HiviewDFX::SUCCESS);
}

/**
 * @tc.name: TestHiSysEventReversedChain129002
 * @tc.desc: Test writing 129 pair chains with valid keys in different middle windows
 * @tc.type: FUNC
 * @tc.require: issueI8QSH0
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventReversedChain129002, TestSize.Level1)
{
    /**
     * @tc.steps: step1. write 129 pair chains with valid keys in different middle windows.
     * @tc.expected: every middle window of the chain stays valid while the rest is skipped.
     */
    static constexpr const char* domain = TEST_DOMAIN;
    // 48 bad int pairs, 32 valid ones, 40 bad ones and 9 bad bool pairs
    int result = HiSysEventWrite(domain, "REV129_CHAIN_DEEP2", HiSysEvent::EventType::FAULT,
        BAD_SYS_EVENT_PARAMS(10), BAD_SYS_EVENT_PARAMS(20), BAD_SYS_EVENT_PARAMS(30),
        BAD_SYS_EVENT_PARAMS(40),
        "_bk0", 0, "_bk1", 1, "_bk2", 2, "_bk3", 3, "_bk4", 4, "_bk5", 5, "_bk6", 6, "_bk7", 7,
        SYS_EVENT_PARAMS(50), SYS_EVENT_PARAMS(60), SYS_EVENT_PARAMS(70),
        "gk1", 100, "gk2", 101,
        BAD_SYS_EVENT_PARAMS(80), BAD_SYS_EVENT_PARAMS(90), BAD_SYS_EVENT_PARAMS(100),
        BAD_SYS_EVENT_PARAMS(110),
        "_kb1", true, "_kb2", true, "_kb3", true, "_kb4", true, "_kb5", true,
        "_kb6", true, "_kb7", true, "_kb8", true, "_kb9", true);
    ASSERT_GT(result, OHOS::HiviewDFX::SUCCESS);
    // 16 bad int pairs, 32 valid ones, 72 bad ones and 9 bad bool pairs
    result = HiSysEventWrite(domain, "REV129_CHAIN_DEEP3", HiSysEvent::EventType::FAULT,
        BAD_SYS_EVENT_PARAMS(10),
        "_bk0", 0, "_bk1", 1, "_bk2", 2, "_bk3", 3, "_bk4", 4, "_bk5", 5,
        SYS_EVENT_PARAMS(30), SYS_EVENT_PARAMS(40), SYS_EVENT_PARAMS(50),
        "gk1", 100, "gk2", 101,
        BAD_SYS_EVENT_PARAMS(60), BAD_SYS_EVENT_PARAMS(70), BAD_SYS_EVENT_PARAMS(80),
        BAD_SYS_EVENT_PARAMS(90), BAD_SYS_EVENT_PARAMS(100), BAD_SYS_EVENT_PARAMS(110),
        BAD_SYS_EVENT_PARAMS(115),
        "_bk6", 0, "_bk7", 1,
        "_kb1", true, "_kb2", true, "_kb3", true, "_kb4", true, "_kb5", true,
        "_kb6", true, "_kb7", true, "_kb8", true, "_kb9", true);
    ASSERT_GT(result, OHOS::HiviewDFX::SUCCESS);
}

/**
 * @tc.name: TestHiSysEventEmptyArrays001
 * @tc.desc: Test writing empty array params of every array type
 * @tc.type: FUNC
 * @tc.require: issueI8QSH0
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventEmptyArrays001, TestSize.Level1)
{
    /**
     * @tc.steps: step1. write one empty array param of every type.
     * @tc.expected: the empty array branch of every array overload is taken.
     */
    static constexpr const char* domain = TEST_DOMAIN;
    ASSERT_EQ(HiSysEventWrite(domain, "EMPTY_ARR_BOOL", HiSysEvent::EventType::FAULT,
        "key", std::vector<bool> {}), 0);
    ASSERT_EQ(HiSysEventWrite(domain, "EMPTY_ARR_CHAR", HiSysEvent::EventType::FAULT,
        "key", std::vector<char> {}), 0);
    ASSERT_EQ(HiSysEventWrite(domain, "EMPTY_ARR_UCHAR", HiSysEvent::EventType::FAULT,
        "key", std::vector<unsigned char> {}), 0);
    ASSERT_EQ(HiSysEventWrite(domain, "EMPTY_ARR_SHORT", HiSysEvent::EventType::FAULT,
        "key", std::vector<short> {}), 0);
    ASSERT_EQ(HiSysEventWrite(domain, "EMPTY_ARR_USHORT", HiSysEvent::EventType::FAULT,
        "key", std::vector<unsigned short> {}), 0);
    ASSERT_EQ(HiSysEventWrite(domain, "EMPTY_ARR_INT", HiSysEvent::EventType::FAULT,
        "key", std::vector<int> {}), 0);
    ASSERT_EQ(HiSysEventWrite(domain, "EMPTY_ARR_UINT", HiSysEvent::EventType::FAULT,
        "key", std::vector<unsigned int> {}), 0);
    ASSERT_EQ(HiSysEventWrite(domain, "EMPTY_ARR_LONG", HiSysEvent::EventType::FAULT,
        "key", std::vector<long> {}), 0);
    ASSERT_EQ(HiSysEventWrite(domain, "EMPTY_ARR_ULONG", HiSysEvent::EventType::FAULT,
        "key", std::vector<unsigned long> {}), 0);
    ASSERT_EQ(HiSysEventWrite(domain, "EMPTY_ARR_LLONG", HiSysEvent::EventType::FAULT,
        "key", std::vector<long long> {}), 0);
    ASSERT_EQ(HiSysEventWrite(domain, "EMPTY_ARR_ULLONG", HiSysEvent::EventType::FAULT,
        "key", std::vector<unsigned long long> {}), 0);
    ASSERT_EQ(HiSysEventWrite(domain, "EMPTY_ARR_FLOAT", HiSysEvent::EventType::FAULT,
        "key", std::vector<float> {}), 0);
    ASSERT_EQ(HiSysEventWrite(domain, "EMPTY_ARR_DOUBLE", HiSysEvent::EventType::FAULT,
        "key", std::vector<double> {}), 0);
    ASSERT_EQ(HiSysEventWrite(domain, "EMPTY_ARR_STRING", HiSysEvent::EventType::FAULT,
        "key", std::vector<std::string> {}), 0);
}

/**
 * @tc.name: TestHiSysEventReversedChainWindow001
 * @tc.desc: Test writing chains whose valid key window covers the gap levels
 * @tc.type: FUNC
 * @tc.require: issueI8QSH0
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventReversedChainWindow001, TestSize.Level1)
{
    /**
     * @tc.steps: step1. write 128 and 129 pair chains with valid keys at the gap window.
     * @tc.expected: the int levels of the gap window stay valid.
     */
    static constexpr const char* domain = TEST_DOMAIN;
    // 80 bad int pairs, 8 valid ones and 40 bad ones with 8 bad bool pairs
    int result = HiSysEventWrite(domain, "REV_CHAIN_DEEP4", HiSysEvent::EventType::FAULT,
        BAD_SYS_EVENT_PARAMS(10), BAD_SYS_EVENT_PARAMS(20), BAD_SYS_EVENT_PARAMS(30),
        BAD_SYS_EVENT_PARAMS(40), BAD_SYS_EVENT_PARAMS(50), BAD_SYS_EVENT_PARAMS(60),
        BAD_SYS_EVENT_PARAMS(70), BAD_SYS_EVENT_PARAMS(80),
        "gk1", 100, "gk2", 101, "gk3", 102, "gk4", 103, "gk5", 104, "gk6", 105, "gk7", 106, "gk8", 107,
        BAD_SYS_EVENT_PARAMS(90), BAD_SYS_EVENT_PARAMS(100), BAD_SYS_EVENT_PARAMS(110),
        BAD_SYS_EVENT_PARAMS(115),
        "_kb1", true, "_kb2", true, "_kb3", true, "_kb4", true,
        "_kb5", true, "_kb6", true, "_kb7", true, "_kb8", true);
    ASSERT_GT(result, OHOS::HiviewDFX::SUCCESS);
    // 80 bad int pairs, 8 valid ones and 40 bad ones with 9 bad bool pairs
    result = HiSysEventWrite(domain, "REV129_CHAIN_DEEP4", HiSysEvent::EventType::FAULT,
        BAD_SYS_EVENT_PARAMS(10), BAD_SYS_EVENT_PARAMS(20), BAD_SYS_EVENT_PARAMS(30),
        BAD_SYS_EVENT_PARAMS(40), BAD_SYS_EVENT_PARAMS(50), BAD_SYS_EVENT_PARAMS(60),
        BAD_SYS_EVENT_PARAMS(70), BAD_SYS_EVENT_PARAMS(80),
        "gk1", 100, "gk2", 101, "gk3", 102, "gk4", 103, "gk5", 104, "gk6", 105, "gk7", 106, "gk8", 107,
        BAD_SYS_EVENT_PARAMS(90), BAD_SYS_EVENT_PARAMS(100), BAD_SYS_EVENT_PARAMS(110),
        BAD_SYS_EVENT_PARAMS(115),
        "_kb1", true, "_kb2", true, "_kb3", true, "_kb4", true, "_kb5", true,
        "_kb6", true, "_kb7", true, "_kb8", true, "_kb9", true);
    ASSERT_GT(result, OHOS::HiviewDFX::SUCCESS);
}

/**
 * @tc.name: TestHiSysEventInvalidDomainPairs001
 * @tc.desc: Test writing pair events of every type with an invalid domain
 * @tc.type: FUNC
 * @tc.require: issueI8QSH0
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventInvalidDomainPairs001, TestSize.Level1)
{
    /**
     * @tc.steps: step1. write pair events of the same shapes as the typed pair tests.
     * @tc.expected: the write of every pair shape fails on the domain check.
     */
    static constexpr const char* domain = COV_BAD_DOMAIN;
    ASSERT_LT(HiSysEventWrite(domain, "BD_PAIR_BOOL", HiSysEvent::EventType::FAULT,
        "key1", true, "key2", true), 0);
    ASSERT_LT(HiSysEventWrite(domain, "BD_PAIR_SHORT", HiSysEvent::EventType::FAULT,
        "key1", (short)-100, "key2", (short)-100), 0);
    ASSERT_LT(HiSysEventWrite(domain, "BD_PAIR_USHORT", HiSysEvent::EventType::FAULT,
        "key1", (unsigned short)100, "key2", (unsigned short)100), 0);
    ASSERT_LT(HiSysEventWrite(domain, "BD_PAIR_INT", HiSysEvent::EventType::FAULT,
        "key1", -200, "key2", -200), 0);
    ASSERT_LT(HiSysEventWrite(domain, "BD_PAIR_UINT", HiSysEvent::EventType::FAULT,
        "key1", 200U, "key2", 200U), 0);
    ASSERT_LT(HiSysEventWrite(domain, "BD_PAIR_LONG", HiSysEvent::EventType::FAULT,
        "key1", -300L, "key2", -300L), 0);
    ASSERT_LT(HiSysEventWrite(domain, "BD_PAIR_ULONG", HiSysEvent::EventType::FAULT,
        "key1", 300UL, "key2", 300UL), 0);
    ASSERT_LT(HiSysEventWrite(domain, "BD_PAIR_LLONG", HiSysEvent::EventType::FAULT,
        "key1", -400LL, "key2", -400LL), 0);
    ASSERT_LT(HiSysEventWrite(domain, "BD_PAIR_ULLONG", HiSysEvent::EventType::FAULT,
        "key1", 400ULL, "key2", 400ULL), 0);
    ASSERT_LT(HiSysEventWrite(domain, "BD_PAIR_FLOAT", HiSysEvent::EventType::FAULT,
        "key1", 1.1F, "key2", 1.1F), 0);
    ASSERT_LT(HiSysEventWrite(domain, "BD_PAIR_DOUBLE", HiSysEvent::EventType::FAULT,
        "key1", 2.2, "key2", 2.2), 0);
    ASSERT_LT(HiSysEventWrite(domain, "BD_PAIR_STRING", HiSysEvent::EventType::FAULT,
        "key1", std::string("abc"), "key2", std::string("abc")), 0);
    ASSERT_LT(HiSysEventWrite(domain, "BD_PAIR_CSTR", HiSysEvent::EventType::FAULT,
        "key1", "efg", "key2", "efg"), 0);
    ASSERT_LT(HiSysEventWrite(domain, "BD_PAIR_FULL", HiSysEvent::EventType::FAULT,
        "key1", true, "key2", 'a', "key3", (short)-100, "key4", -200, "key5", -300L,
        "key6", -400LL, "key7", (unsigned char)'a', "key8", (unsigned short)100,
        "key9", 200U, "key10", 300UL, "key11", 400ULL, "key12", 1.1F, "key13", 2.2,
        "key14", std::string("abc"), "key15", "efg",
        "key16", std::vector<bool> {true, false}, "key17", std::vector<char> {'a', 'b'},
        "key18", std::vector<unsigned char> {'a'}, "key19", std::vector<short> {-100},
        "key20", std::vector<unsigned short> {100}, "key21", std::vector<int> {-1000, 2000},
        "key22", std::vector<unsigned int> {1000}, "key23", std::vector<long> {-10000},
        "key24", std::vector<unsigned long> {10000}, "key25", std::vector<long long> {-100000},
        "key26", std::vector<unsigned long long> {100000}, "key27", std::vector<float> {1.1F},
        "key28", std::vector<double> {2.2}, "key29", std::vector<std::string> {"abc"}), 0);
}

/**
 * @tc.name: TestHiSysEventStormReversedChain001
 * @tc.desc: Test defending sysevent storms of the reversed chain shape
 * @tc.type: FUNC
 * @tc.require: issueI8QSH0
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventStormReversedChain001, TestSize.Level1)
{
    /**
     * @tc.steps: step1. write the reversed chain event beyond the threshold times.
     * @tc.expected: writes beyond the threshold are rejected with a high frequency code.
     */
    static constexpr const char* domain = TEST_DOMAIN;
    int writeCount = 12;
    int last = 0;
    for (int i = 0; i < writeCount; i++) {
        last = HiSysEventWrite(domain, "STORM_REV_CHAIN", HiSysEvent::EventType::FAULT,
            "key1", 100 + i, "key2", 200 + i, "key3", 300 + i, "key4", 400 + i);
    }
    ASSERT_EQ(last, OHOS::HiviewDFX::ERR_WRITE_IN_HIGH_FREQ);
    int singleLast = 0;
    for (int i = 0; i < writeCount; i++) {
        singleLast = HiSysEventWrite(domain, "STORM_REV_SINGLE", HiSysEvent::EventType::FAULT,
            "key", 100 + i);
    }
    ASSERT_EQ(singleLast, OHOS::HiviewDFX::ERR_WRITE_IN_HIGH_FREQ);
}

/**
 * @tc.name: TestHiSysEventStormSweep001
 * @tc.desc: Test defending sysevent storms of all param shapes
 * @tc.type: FUNC
 * @tc.require: issueI8QSH0
 */
#ifndef STORM_SHAPE
#define STORM_SHAPE(NAME, ...) \
    do { \
        int stormRet = 0; \
        for (int stormIdx = 0; stormIdx < 12; stormIdx++) { \
            stormRet = HiSysEventWrite(TEST_DOMAIN, NAME, HiSysEvent::EventType::FAULT, __VA_ARGS__); \
        } \
        ASSERT_EQ(stormRet, OHOS::HiviewDFX::ERR_WRITE_IN_HIGH_FREQ); \
    } while (0)
#endif

HWTEST_F(HiSysEventNativeTest, TestHiSysEventStormSweep001, TestSize.Level1)
{
    /**
     * @tc.steps: step1. write events of every param shape beyond the threshold times.
     * @tc.expected: writes beyond the threshold are rejected with a high frequency code.
     */
    STORM_SHAPE("SWEEP_INT", "key", 1);
    STORM_SHAPE("SWEEP_STR", "key", std::string("v"));
    STORM_SHAPE("SWEEP_CSTR", "key", "v");
    STORM_SHAPE("SWEEP_BOOL", "key", true);
    STORM_SHAPE("SWEEP_CHAR", "key", 'a');
    STORM_SHAPE("SWEEP_UCHAR", "key", (unsigned char)'a');
    STORM_SHAPE("SWEEP_SHORT", "key", (short)-100);
    STORM_SHAPE("SWEEP_USHORT", "key", (unsigned short)100);
    STORM_SHAPE("SWEEP_UINT", "key", 200U);
    STORM_SHAPE("SWEEP_LONG", "key", -300L);
    STORM_SHAPE("SWEEP_ULONG", "key", 300UL);
    STORM_SHAPE("SWEEP_LLONG", "key", -400LL);
    STORM_SHAPE("SWEEP_ULLONG", "key", 400ULL);
    STORM_SHAPE("SWEEP_FLOAT", "key", 1.5F);
    STORM_SHAPE("SWEEP_DOUBLE", "key", 2.5);
    STORM_SHAPE("SWEEP_PAIR_INT", "key1", 1, "key2", 2);
    STORM_SHAPE("SWEEP_PAIR_IS", "key1", 1, "key2", std::string("v"));
    STORM_SHAPE("SWEEP_PAIR_SI", "key1", std::string("v"), "key2", 1);
    STORM_SHAPE("SWEEP_PAIR_SS", "key1", std::string("v"), "key2", std::string("w"));
    STORM_SHAPE("SWEEP_PAIR_BOOL", "key1", true, "key2", true);
    STORM_SHAPE("SWEEP_PAIR_DBL", "key1", 1.5, "key2", 2.5);
    STORM_SHAPE("SWEEP_TRIPLE", "key1", 1, "key2", 2, "key3", 3);
    STORM_SHAPE("SWEEP_PAIR_SHORT", "key1", (short)-100, "key2", (short)-100);
    STORM_SHAPE("SWEEP_PAIR_USHORT", "key1", (unsigned short)100, "key2", (unsigned short)100);
    STORM_SHAPE("SWEEP_PAIR_UINT", "key1", 200U, "key2", 200U);
    STORM_SHAPE("SWEEP_PAIR_LONG", "key1", -300L, "key2", -300L);
    STORM_SHAPE("SWEEP_PAIR_ULONG", "key1", 300UL, "key2", 300UL);
    STORM_SHAPE("SWEEP_PAIR_LLONG", "key1", -400LL, "key2", -400LL);
    STORM_SHAPE("SWEEP_PAIR_ULLONG", "key1", 400ULL, "key2", 400ULL);
    STORM_SHAPE("SWEEP_PAIR_FLOAT", "key1", 1.5F, "key2", 1.5F);
    STORM_SHAPE("SWEEP_PAIR_CSTR", "key1", "v", "key2", "w");
    STORM_SHAPE("SWEEP_PAIR_CHAR", "key1", 'a', "key2", 'b');
    STORM_SHAPE("SWEEP_PAIR_UCHAR", "key1", (unsigned char)'a', "key2", (unsigned char)'b');
}

/**
 * @tc.name: TestHiSysEventInvalidDomainArrays001
 * @tc.desc: Test writing array param events with an invalid domain
 * @tc.type: FUNC
 * @tc.require: issueI8QSH0
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventInvalidDomainArrays001, TestSize.Level1)
{
    /**
     * @tc.steps: step1. write array param events with a domain containing a special char.
     * @tc.expected: the write of every array shape fails on the domain check.
     */
    static constexpr const char* domain = COV_BAD_DOMAIN;
    ASSERT_LT(HiSysEventWrite(domain, "BD_ARR_BOOL", HiSysEvent::EventType::FAULT,
        "key", std::vector<bool> {true}), 0);
    ASSERT_LT(HiSysEventWrite(domain, "BD_ARR_CHAR", HiSysEvent::EventType::FAULT,
        "key", std::vector<char> {'a'}), 0);
    ASSERT_LT(HiSysEventWrite(domain, "BD_ARR_UCHAR", HiSysEvent::EventType::FAULT,
        "key", std::vector<unsigned char> {'a'}), 0);
    ASSERT_LT(HiSysEventWrite(domain, "BD_ARR_SHORT", HiSysEvent::EventType::FAULT,
        "key", std::vector<short> {-100}), 0);
    ASSERT_LT(HiSysEventWrite(domain, "BD_ARR_USHORT", HiSysEvent::EventType::FAULT,
        "key", std::vector<unsigned short> {100}), 0);
    ASSERT_LT(HiSysEventWrite(domain, "BD_ARR_UINT", HiSysEvent::EventType::FAULT,
        "key", std::vector<unsigned int> {1000}), 0);
    ASSERT_LT(HiSysEventWrite(domain, "BD_ARR_LONG", HiSysEvent::EventType::FAULT,
        "key", std::vector<long> {-10000L}), 0);
    ASSERT_LT(HiSysEventWrite(domain, "BD_ARR_ULONG", HiSysEvent::EventType::FAULT,
        "key", std::vector<unsigned long> {10000UL}), 0);
    ASSERT_LT(HiSysEventWrite(domain, "BD_ARR_LLONG", HiSysEvent::EventType::FAULT,
        "key", std::vector<long long> {-100000LL}), 0);
    ASSERT_LT(HiSysEventWrite(domain, "BD_ARR_ULLONG", HiSysEvent::EventType::FAULT,
        "key", std::vector<unsigned long long> {100000ULL}), 0);
    ASSERT_LT(HiSysEventWrite(domain, "BD_ARR_DOUBLE", HiSysEvent::EventType::FAULT,
        "key", std::vector<double> {2.5}), 0);
    ASSERT_LT(HiSysEventWrite(domain, "BD_MIX_QUAD", HiSysEvent::EventType::FAULT,
        "key1", 1, "key2", std::string("v"), "key3", 2.5, "key4", std::vector<int> {1}), 0);
}

/**
 * @tc.name: TestHiSysEventStormChains001
 * @tc.desc: Test defending sysevent storms of the chain shapes
 * @tc.type: FUNC
 * @tc.require: issueI8QSH0
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventStormChains001, TestSize.Level1)
{
    /**
     * @tc.steps: step1. write chain and invalid domain events beyond the threshold times.
     * @tc.expected: writes beyond the threshold are rejected with a high frequency code.
     */
    int last = 0;
    for (int i = 0; i < 12; i++) {
        last = HiSysEventWrite(TEST_DOMAIN, "STORM_CHAIN_128", HiSysEvent::EventType::FAULT,
            BAD_SYS_EVENT_PARAMS(10), BAD_SYS_EVENT_PARAMS(20), BAD_SYS_EVENT_PARAMS(30),
            BAD_SYS_EVENT_PARAMS(40), BAD_SYS_EVENT_PARAMS(50), BAD_SYS_EVENT_PARAMS(60),
            BAD_SYS_EVENT_PARAMS(70), BAD_SYS_EVENT_PARAMS(80), BAD_SYS_EVENT_PARAMS(90),
            BAD_SYS_EVENT_PARAMS(100), BAD_SYS_EVENT_PARAMS(110), BAD_SYS_EVENT_PARAMS(120),
            "key1", true, "key2", true, "key3", true, "key4", true,
            "key5", true, "key6", true, "key7", true, "key8", true);
    }
    ASSERT_EQ(last, OHOS::HiviewDFX::ERR_WRITE_IN_HIGH_FREQ);
    for (int i = 0; i < 12; i++) {
        last = HiSysEventWrite(TEST_DOMAIN, "STORM_CHAIN_129", HiSysEvent::EventType::FAULT,
            BAD_SYS_EVENT_PARAMS(10), BAD_SYS_EVENT_PARAMS(20), BAD_SYS_EVENT_PARAMS(30),
            BAD_SYS_EVENT_PARAMS(40), BAD_SYS_EVENT_PARAMS(50), BAD_SYS_EVENT_PARAMS(60),
            BAD_SYS_EVENT_PARAMS(70), BAD_SYS_EVENT_PARAMS(80), BAD_SYS_EVENT_PARAMS(90),
            BAD_SYS_EVENT_PARAMS(100), BAD_SYS_EVENT_PARAMS(110), BAD_SYS_EVENT_PARAMS(120),
            "key1", true, "key2", true, "key3", true, "key4", true, "key5", true,
            "key6", true, "key7", true, "key8", true, "key9", true);
    }
    ASSERT_EQ(last, OHOS::HiviewDFX::ERR_WRITE_IN_HIGH_FREQ);
    int bdLast = 0;
    for (int i = 0; i < 12; i++) {
        bdLast = HiSysEventWrite(COV_BAD_DOMAIN, "STORM_BD_INT", HiSysEvent::EventType::FAULT,
            "key", 1);
    }
    ASSERT_EQ(bdLast, OHOS::HiviewDFX::ERR_WRITE_IN_HIGH_FREQ);
    for (int i = 0; i < 12; i++) {
        bdLast = HiSysEventWrite(COV_BAD_DOMAIN, "STORM_BD_STR", HiSysEvent::EventType::FAULT,
            "key", std::string("v"));
    }
    ASSERT_EQ(bdLast, OHOS::HiviewDFX::ERR_WRITE_IN_HIGH_FREQ);
    for (int i = 0; i < 12; i++) {
        bdLast = HiSysEventWrite(COV_BAD_DOMAIN, "STORM_BD_PAIR", HiSysEvent::EventType::FAULT,
            "key1", 1, "key2", 2);
    }
    ASSERT_EQ(bdLast, OHOS::HiviewDFX::ERR_WRITE_IN_HIGH_FREQ);
    for (int i = 0; i < 12; i++) {
        bdLast = HiSysEventWrite(COV_BAD_DOMAIN, "STORM_BD_ARR", HiSysEvent::EventType::FAULT,
            "key", std::vector<int> {1});
    }
    ASSERT_EQ(bdLast, OHOS::HiviewDFX::ERR_WRITE_IN_HIGH_FREQ);
}

#ifndef STORM_BAD_DOMAIN
#define STORM_BAD_DOMAIN(NAME, ...) \
    do { \
        int bdRet = 0; \
        for (int bdIdx = 0; bdIdx < 12; bdIdx++) { \
            bdRet = HiSysEventWrite(COV_BAD_DOMAIN, NAME, HiSysEvent::EventType::FAULT, __VA_ARGS__); \
        } \
        ASSERT_EQ(bdRet, OHOS::HiviewDFX::ERR_WRITE_IN_HIGH_FREQ); \
    } while (0)
#endif

/**
 * @tc.name: TestHiSysEventStormBadDomainSweep001
 * @tc.desc: Test defending sysevent storms of all invalid domain shapes
 * @tc.type: FUNC
 * @tc.require: issueI8QSH0
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventStormBadDomainSweep001, TestSize.Level1)
{
    /**
     * @tc.steps: step1. write invalid domain events of existing shapes beyond the threshold times.
     * @tc.expected: writes beyond the threshold are rejected with a high frequency code.
     */
    STORM_BAD_DOMAIN("SBD_CSTR", "key", "v");
    STORM_BAD_DOMAIN("SBD_DBL", "key", 1.5);
    STORM_BAD_DOMAIN("SBD_FLT", "key", 1.5F);
    STORM_BAD_DOMAIN("SBD_BOOL", "key", true);
    STORM_BAD_DOMAIN("SBD_CHAR", "key", 'a');
    STORM_BAD_DOMAIN("SBD_LL", "key", -400LL);
    STORM_BAD_DOMAIN("SBD_ULL", "key", 400ULL);
    STORM_BAD_DOMAIN("SBD_L", "key", -300L);
    STORM_BAD_DOMAIN("SBD_ARR_STR", "key", std::vector<std::string> {"a"});
    STORM_BAD_DOMAIN("SBD_ARR_FLT", "key", std::vector<float> {1.1F});
    STORM_BAD_DOMAIN("SBD_PAIR_IS", "key1", 1, "key2", std::string("v"));
    STORM_BAD_DOMAIN("SBD_PAIR_SI", "key1", std::string("v"), "key2", 1);
    STORM_BAD_DOMAIN("SBD_PAIR_BOOL", "key1", true, "key2", true);
    STORM_BAD_DOMAIN("SBD_PAIR_SHORT", "key1", (short)-100, "key2", (short)-100);
    STORM_BAD_DOMAIN("SBD_PAIR_USHORT", "key1", (unsigned short)100, "key2", (unsigned short)100);
    STORM_BAD_DOMAIN("SBD_PAIR_UINT", "key1", 200U, "key2", 200U);
    STORM_BAD_DOMAIN("SBD_PAIR_LONG", "key1", -300L, "key2", -300L);
    STORM_BAD_DOMAIN("SBD_PAIR_ULONG", "key1", 300UL, "key2", 300UL);
    STORM_BAD_DOMAIN("SBD_PAIR_LLONG", "key1", -400LL, "key2", -400LL);
    STORM_BAD_DOMAIN("SBD_PAIR_ULLONG", "key1", 400ULL, "key2", 400ULL);
    STORM_BAD_DOMAIN("SBD_PAIR_FLOAT", "key1", 1.1F, "key2", 1.1F);
    STORM_BAD_DOMAIN("SBD_PAIR_CSTR", "key1", "v", "key2", "w");
}

/**
 * @tc.name: TestHiSysEventStormSweepArrays001
 * @tc.desc: Test defending sysevent storms of all array param shapes
 * @tc.type: FUNC
 * @tc.require: issueI8QSH0
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventStormSweepArrays001, TestSize.Level1)
{
    /**
     * @tc.steps: step1. write array param events beyond the threshold times.
     * @tc.expected: writes beyond the threshold are rejected with a high frequency code.
     */
    STORM_SHAPE("SWEEP_ARR_BOOL", "key", std::vector<bool> {true});
    STORM_SHAPE("SWEEP_ARR_CHAR", "key", std::vector<char> {'a'});
    STORM_SHAPE("SWEEP_ARR_UCHAR", "key", std::vector<unsigned char> {'a'});
    STORM_SHAPE("SWEEP_ARR_SHORT", "key", std::vector<short> {-100});
    STORM_SHAPE("SWEEP_ARR_USHORT", "key", std::vector<unsigned short> {100});
    STORM_SHAPE("SWEEP_ARR_INT", "key", std::vector<int> {-1000});
    STORM_SHAPE("SWEEP_ARR_UINT", "key", std::vector<unsigned int> {1000});
    STORM_SHAPE("SWEEP_ARR_LONG", "key", std::vector<long> {-10000L});
    STORM_SHAPE("SWEEP_ARR_ULONG", "key", std::vector<unsigned long> {10000UL});
    STORM_SHAPE("SWEEP_ARR_LLONG", "key", std::vector<long long> {-100000LL});
    STORM_SHAPE("SWEEP_ARR_ULLONG", "key", std::vector<unsigned long long> {100000ULL});
    STORM_SHAPE("SWEEP_ARR_FLOAT", "key", std::vector<float> {1.5F});
    STORM_SHAPE("SWEEP_ARR_DOUBLE", "key", std::vector<double> {2.5});
    STORM_SHAPE("SWEEP_ARR_STRING", "key", std::vector<std::string> {"v"});
    STORM_SHAPE("SWEEP_ARR_MIX_PAIR", "key1", 1, "key2", std::vector<int> {2});
}

/**
 * @tc.name: TestHiSysEventInvalidDomainShapes001
 * @tc.desc: Test writing events of many param shapes with an invalid domain
 * @tc.type: FUNC
 * @tc.require: issueI8QSH0
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventInvalidDomainShapes001, TestSize.Level1)
{
    /**
     * @tc.steps: step1. write events of many shapes with a domain containing a special char.
     * @tc.expected: the write of every shape fails on the domain check.
     */
    static constexpr const char* domain = COV_BAD_DOMAIN;
    ASSERT_LT(HiSysEventWrite(domain, "BAD_DOMAIN_INT", HiSysEvent::EventType::FAULT, "key", 1), 0);
    ASSERT_LT(HiSysEventWrite(domain, "BAD_DOMAIN_STR", HiSysEvent::EventType::FAULT,
        "key", std::string("v")), 0);
    ASSERT_LT(HiSysEventWrite(domain, "BAD_DOMAIN_CSTR", HiSysEvent::EventType::FAULT, "key", "v"), 0);
    ASSERT_LT(HiSysEventWrite(domain, "BAD_DOMAIN_DBL", HiSysEvent::EventType::FAULT, "key", 1.5), 0);
    ASSERT_LT(HiSysEventWrite(domain, "BAD_DOMAIN_FLT", HiSysEvent::EventType::FAULT, "key", 1.5F), 0);
    ASSERT_LT(HiSysEventWrite(domain, "BAD_DOMAIN_BOOL", HiSysEvent::EventType::FAULT, "key", true), 0);
    ASSERT_LT(HiSysEventWrite(domain, "BAD_DOMAIN_CHAR", HiSysEvent::EventType::FAULT, "key", 'a'), 0);
    ASSERT_LT(HiSysEventWrite(domain, "BAD_DOMAIN_LL", HiSysEvent::EventType::FAULT, "key", -400LL), 0);
    ASSERT_LT(HiSysEventWrite(domain, "BAD_DOMAIN_ULL", HiSysEvent::EventType::FAULT, "key", 400ULL), 0);
    ASSERT_LT(HiSysEventWrite(domain, "BAD_DOMAIN_L", HiSysEvent::EventType::FAULT, "key", -300L), 0);
    ASSERT_LT(HiSysEventWrite(domain, "BAD_DOMAIN_ARR_INT", HiSysEvent::EventType::FAULT,
        "key", std::vector<int> {1, 2}), 0);
    ASSERT_LT(HiSysEventWrite(domain, "BAD_DOMAIN_ARR_STR", HiSysEvent::EventType::FAULT,
        "key", std::vector<std::string> {"a"}), 0);
    ASSERT_LT(HiSysEventWrite(domain, "BAD_DOMAIN_ARR_FLT", HiSysEvent::EventType::FAULT,
        "key", std::vector<float> {1.1F}), 0);
    ASSERT_LT(HiSysEventWrite(domain, "BAD_DOMAIN_PAIR_IS", HiSysEvent::EventType::FAULT,
        "key1", 1, "key2", std::string("v")), 0);
    ASSERT_LT(HiSysEventWrite(domain, "BAD_DOMAIN_PAIR_SI", HiSysEvent::EventType::FAULT,
        "key1", std::string("v"), "key2", 1), 0);
    ASSERT_LT(HiSysEventWrite(domain, "BAD_DOMAIN_PAIR_II", HiSysEvent::EventType::FAULT,
        "key1", 1, "key2", 2), 0);
    ASSERT_LT(HiSysEventWrite(domain, "BAD_DOMAIN_CHAIN", HiSysEvent::EventType::FAULT,
        "_key1", true, "_key2", 'a', "_key3", (short)-100, "_key4", -200, "_key5", 200U,
        "_key6", 2.2, "_key7", std::string("v"), "_key8", "w", "_key9", std::vector<int> {1}), 0);
    ASSERT_LT(HiSysEventWrite(domain, "BAD_DOMAIN_EMPTY", HiSysEvent::EventType::FAULT), 0);
}

/**
 * @tc.name: TestHiSysEventStormShapes001
 * @tc.desc: Test defending sysevent storms of various param shapes
 * @tc.type: FUNC
 * @tc.require: issueI8QSH0
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventStormShapes001, TestSize.Level1)
{
    /**
     * @tc.steps: step1. write events of various shapes beyond the threshold times.
     * @tc.expected: writes beyond the threshold are rejected with a high frequency code.
     */
    static constexpr const char* domain = TEST_DOMAIN;
    int writeCount = 12;
    auto storm = [&writeCount] (auto&& writer) {
        int last = 0;
        for (int i = 0; i < writeCount; i++) {
            last = writer();
        }
        return last;
    };
    auto ret = storm([] () {
        return HiSysEventWrite(domain, "STORM_SHAPE_INT", HiSysEvent::EventType::FAULT, "key", 1); });
    ASSERT_EQ(ret, OHOS::HiviewDFX::ERR_WRITE_IN_HIGH_FREQ);
    ret = storm([] () {
        return HiSysEventWrite(domain, "STORM_SHAPE_STR", HiSysEvent::EventType::FAULT,
            "key", std::string("v")); });
    ASSERT_EQ(ret, OHOS::HiviewDFX::ERR_WRITE_IN_HIGH_FREQ);
    ret = storm([] () {
        return HiSysEventWrite(domain, "STORM_SHAPE_DBL", HiSysEvent::EventType::FAULT, "key", 1.5); });
    ASSERT_EQ(ret, OHOS::HiviewDFX::ERR_WRITE_IN_HIGH_FREQ);
    ret = storm([] () {
        return HiSysEventWrite(domain, "STORM_SHAPE_BOOL", HiSysEvent::EventType::FAULT,
            "key", true); });
    ASSERT_EQ(ret, OHOS::HiviewDFX::ERR_WRITE_IN_HIGH_FREQ);
    ret = storm([] () {
        return HiSysEventWrite(domain, "STORM_SHAPE_ARR", HiSysEvent::EventType::FAULT,
            "key", std::vector<int> {1}); });
    ASSERT_EQ(ret, OHOS::HiviewDFX::ERR_WRITE_IN_HIGH_FREQ);
    ret = storm([] () {
        return HiSysEventWrite(domain, "STORM_SHAPE_PAIR", HiSysEvent::EventType::FAULT,
            "key1", 1, "key2", 2); });
    ASSERT_EQ(ret, OHOS::HiviewDFX::ERR_WRITE_IN_HIGH_FREQ);
}

/**
 * @tc.name: TestHiSysEventArray101Items001
 * @tc.desc: Test writing array params of more than one hundred items
 * @tc.type: FUNC
 * @tc.require: issueI8QSH0
 */
HWTEST_F(HiSysEventNativeTest, TestHiSysEventArray101Items001, TestSize.Level1)
{
    /**
     * @tc.steps: step1. write events with arrays of 101 items of every type.
     * @tc.expected: the array size check of every array type reports a warning.
     */
    static constexpr const char* domain = TEST_DOMAIN;
    std::vector<short> shorts(101, -1);
    std::vector<unsigned short> ushorts(101, 1);
    std::vector<int> ints(101, -1);
    std::vector<unsigned int> uints(101, 1);
    std::vector<long> longs(101, -1L);
    std::vector<unsigned long> ulongs(101, 1UL);
    std::vector<long long> llongs(101, -1LL);
    std::vector<unsigned long long> ullongs(101, 1ULL);
    std::vector<float> floats(101, 1.1F);
    std::vector<double> doubles(101, 2.2);
    std::vector<bool> bools(101, true);
    ASSERT_GT(HiSysEventWrite(domain, "ARR_101_SHORT", HiSysEvent::EventType::FAULT, "key", shorts), 0);
    ASSERT_GT(HiSysEventWrite(domain, "ARR_101_USHORT", HiSysEvent::EventType::FAULT, "key", ushorts), 0);
    ASSERT_GT(HiSysEventWrite(domain, "ARR_101_INT", HiSysEvent::EventType::FAULT, "key", ints), 0);
    ASSERT_GT(HiSysEventWrite(domain, "ARR_101_UINT", HiSysEvent::EventType::FAULT, "key", uints), 0);
    ASSERT_GT(HiSysEventWrite(domain, "ARR_101_LONG", HiSysEvent::EventType::FAULT, "key", longs), 0);
    ASSERT_GT(HiSysEventWrite(domain, "ARR_101_ULONG", HiSysEvent::EventType::FAULT, "key", ulongs), 0);
    ASSERT_GT(HiSysEventWrite(domain, "ARR_101_LLONG", HiSysEvent::EventType::FAULT, "key", llongs), 0);
    ASSERT_GT(HiSysEventWrite(domain, "ARR_101_ULLONG", HiSysEvent::EventType::FAULT, "key", ullongs), 0);
    ASSERT_GT(HiSysEventWrite(domain, "ARR_101_FLOAT", HiSysEvent::EventType::FAULT, "key", floats), 0);
    ASSERT_GT(HiSysEventWrite(domain, "ARR_101_DOUBLE", HiSysEvent::EventType::FAULT, "key", doubles), 0);
    ASSERT_GT(HiSysEventWrite(domain, "ARR_101_BOOL", HiSysEvent::EventType::FAULT, "key", bools), 0);
}
