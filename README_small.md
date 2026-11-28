# hievent_lite — small设备hisysevent客户端

## 概述

本仓 hievent_lite 在原有 mini 设备事件能力（hievent_lite_static）基础上，
新增 small 设备形态的 hisysevent 客户端实现，由 standard 仓
`base/hiviewdfx/hisysevent` 裁剪适配而来，代码仓结构见设计文档 4.4.3。

## 功能清单（设计文档 4.5.1）

- 支持 hisysevent 打点配置功能
- 提供打点接口（NATIVE 接口），可采集并落盘打点内容
- 支持打点订阅功能
- 支持打点查询功能
- 支持命令行查询/订阅（hisysevent -r/-l/-t/-c）

接口形态：JS + NATIVE；裁剪 ETS、rust 和 hisysevent_easy 接口；裁剪
Export/Subscribe/Unsubscribe（导出/订阅器）功能；裁剪 hitrace 关联打点。

NATIVE 保留能力：打点（HiSysEvent_Write）、订阅监听
（AddListener/RemoveListener）、查询（Query）。
NATIVE 裁剪能力：Export（导出）、Subscribe/Unsubscribe（事件订阅器）。

## 目录结构

```
hievent_lite/
├── interfaces/
│   ├── js/
│   │   └── kits/             # small设备系统事件打点JS接口（JSI，后续迭代）
│   └── native/
│       └── innerkits/
│           ├── hisysevent/           # small设备系统事件打点接口（libhisysevent）
│           └── hisysevent_manager/   # small设备系统事件订阅和查询接口（libhisyseventmanager）
├── adapter/                  # small设备系统事件客户端适配（Binder→samgr_lite）
├── figures/                  # small设备系统事件架构图
├── frameworks/
│   └── native/               # small设备native实现（工具hisysevent + util）
├── command/                  # mini设备事件命令（原有）
├── BUILD.gn                  # 组件构建：hievent_lite（mini）+ hisysevent_small（small）
└── README.md                 # mini 说明
```

## 构建

- small 组件入口：`//base/hiviewdfx/hievent_lite:hisysevent_small`
- mini 组件入口：`//base/hiviewdfx/hievent_lite:hievent_lite`（原有）

small 依赖部件：hilog_lite、samgr_lite、ipc（ipc_lite）、utils_lite、
bounds_checking_function、jsoncpp、permission_lite。

## 适配要点

1. **打点链路不变**：libhisysevent 直接复用 standard 源码（事件编码 + UNIX socket
   上报），仅日志宏改走 hilog_lite featured 的 standard 兼容 API，无需替换宏。
2. **samgr_lite 适配**：adapter/native/idl 用 IClientProxy::Invoke + IpcIo
   序列化重写客户端代理；服务端发现用
   `SAMGR_GetInstance()->GetDefaultFeatureApi("SysEventService")`。
3. **JSON 解析保留**：libhisyseventmanager/hisysevent 工具依赖 jsoncpp，为
   jsoncpp 增加 lite 静态库目标 `jsoncpp_static`。
4. **hitrace 已裁剪**：移除 `HIVIEWDFX_HITRACE_ENABLED` 定义功能（不再依赖
   hitrace，事件头 `isTraceOpened` 恒为 0，不写 trace 信息）。
5. **不提供 hisysevent_easy**：small 裁剪该接口。
6. **裁剪 Export/Subscribe/Unsubscribe**：移除 base_manager/delegate/
   sys_event_service_proxy 三层的导出与事件订阅器链路（funcId 仅保留
   ADD_LISTENER/REMOVE_LISTENER/QUERY），仅保留打点/订阅监听/查询。

## JS 接口（JSI，write 打点）

small 设备 JS 打点接口位于 `interfaces/js/kits/jsi`，基于 ace_engine_lite 的
JSI（JavaScript Interface）重写 standard 的 NAPI，不依赖 node/libuv。

- 模块名：`hisysevent`，JS 侧通过 `require('@ohos.hisysevent')` 或
  `require('hisysevent')` 获取。
- 接口：仅 `write`（打点），其余接口（addWatcher/removeWatcher/query/
  exportSysEvents/subscribe/unsubscribe）裁剪（与 NATIVE 侧裁剪
  Export/Subscribe/Unsubscribe 一致，exportSysEvents/subscribe/unsubscribe
  无底层实现）。
- 使能开关：`hisysevent_small_enable_js`（默认 false，hievent_lite
  BUILD.gn declare_args）。使能时需在 ace_engine_lite 侧同步设置 build
  args `ace_engine_lite_hisysevent_enable=true`（定义
  `FEATURE_MODULE_OHOS_HISYSEVENT=1` 并链接 hisysevent_jsi，见
  ace_lite.gni）。产品使能 JS 打点时两处开关需保持一致。

```js
// 示例：打点一条 FAULT 事件
const hisysevent = require('@ohos.hisysevent');
hisysevent.write({
  domain: 'DEMO',
  name: 'EVENT_NAME',
  eventType: 1, // FAULT=1 STATISTIC=2 SECURITY=3 BEHAVIOR=4，缺省为 FAULT
  params: {
    key1: 'value1',
    key2: 100,
    key3: true,
    key4: [1, 2, 3],
  }
});
```

类型映射（对齐 standard NAPI）：

| JS 类型 | HiSysEventParam 类型 |
|---|---|
| boolean | HISYSEVENT_BOOL |
| number（整数） | HISYSEVENT_INT64 / UINT64 |
| number（浮点） | HISYSEVENT_DOUBLE |
| string | HISYSEVENT_STRING |
| boolean[] | HISYSEVENT_BOOL_ARRAY |
| number[] | HISYSEVENT_INT64_ARRAY / DOUBLE_ARRAY |
| string[] | HISYSEVENT_STRING_ARRAY |

参数数量上限 128（对齐 native MAX_PARAM_NUMBER），参数名长度上限 48。

## 能力对比：small vs standard

对比对象：small（本仓 `hisysevent_small` 部件）vs standard（
`base/hiviewdfx/hisysevent` 仓）。以下为裁剪后的最新能力矩阵（2026-10-20）。

### 能力矩阵

| 能力维度 | standard | small（裁剪后） |
|---|---|---|
| 打点（NATIVE） | ✅ HiSysEvent::Write / HiSysEvent_Write | ✅ 同源复用，接口一致 |
| 打点（JS） | ✅ NAPI `write`（异步，Promise/回调） | ✅ JSI `write`（同步），仅此 1 个 |
| 订阅监听（NATIVE） | ✅ AddListener / RemoveListener | ✅ 同源保留 |
| 订阅监听（JS） | ✅ NAPI addWatcher / removeWatcher | ❌ 裁剪 |
| 查询（NATIVE） | ✅ Query | ✅ 同源保留 |
| 查询（JS） | ✅ NAPI query | ❌ 裁剪 |
| 导出（NATIVE） | ✅ Export | ❌ 裁剪 |
| 导出（JS） | ✅ NAPI exportSysEvents | ❌ 裁剪 |
| 事件订阅器（NATIVE） | ✅ Subscribe / Unsubscribe | ❌ 裁剪 |
| 事件订阅器（JS） | ✅ NAPI subscribe / unsubscribe | ❌ 裁剪 |
| hisysevent_easy | ✅ HiSysEventEasyWrite | ❌ 裁剪 |
| Rust 接口 | ✅ hisysevent_rust | ❌ 裁剪 |
| ETS 接口（ANI） | ✅ ani_hisysevent_package | ❌ 裁剪 |
| 命令行工具 | ✅ hisysevent（-r/-l/-t/-c） | ✅ 同款保留 |
| hitrace 关联打点 | ✅ 可配置 | ❌ 裁剪（isTraceOpened 恒 0） |
| 事件服务端/存储 | ✅ 完整 SysEventService | ❌ 依赖 hiview_lite/small（待办） |
| 打点传输 | ✅ UNIX socket | ✅ 同源（/dev/unix/socket/hisysevent） |
| 订阅/查询 IPC | ✅ 完整 Binder（IDL） | ✅ samgr_lite + IpcIo（funcId 3 个） |

### 裁剪说明（本次）

1. **hitrace 定义功能裁剪**：移除 `HIVIEWDFX_HITRACE_ENABLED` 编译定义功能，
   不再依赖 hitrace 部件；事件头 `isTraceOpened` 恒为 0，不写入 trace 信息，
   删除 traceInfo_ 成员与 TraceInfo 追加逻辑。
2. **Export/Subscribe/Unsubscribe 裁剪**：移除 base_manager → delegate →
   sys_event_service_proxy 三层的导出与事件订阅器调用链；funcId 从 6 个精简为
   3 个（ADD_LISTENER/REMOVE_LISTENER/QUERY）；同时移除仅导出/订阅使用的
   CreateHiviewDir/SetDirPermission 私有辅助。

### 依赖对比

| 依赖 | standard | small（裁剪后） |
|---|---|---|
| 语言运行时 | napi/node/libuv/ets_frontend/runtime_core/hitrace | 无（JSI 走 ace_engine_lite） |
| IPC | ipc（完整 Binder）、samgr | ipc（ipc_lite）、samgr_lite |
| 权限 | access_token、storage_service | permission_lite |
| 工具库 | c_utils、jsoncpp、bounds_checking、hilog | utils_lite、jsoncpp、bounds_checking、hilog_lite |
| 其余 | safwk | hiview_lite（mini 静态库） |

## 待办

- 事件服务端：hiview_lite/small（见设计文档 4.5.2）
- JS 接口其余能力（addWatcher/removeWatcher/query）如需，按 write 同构迭代
  （exportSysEvents/subscribe/unsubscribe 已确定裁剪，无迭代计划）
