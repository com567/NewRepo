# HdyStudentManager

基于 **Qt 6 Widgets + C++20** 的道观管理系统桌面客户端（Windows / MSVC）。
采用「界面层 → 服务层 → 数据访问层 → 领域模型」的分层结构，`Common/` 作为横切的基础设施层被各层复用。

> 本文是对当前代码状态的静态梳理，重点说明**目录结构、类清单、类之间的层次与关系**。
> 路径一律相对项目根目录；所有 `.ui` 的顶层控件都是 `QWidget`（即使类名带 `Dlg`）。

---

## 目录

1. [项目速览](#1-项目速览)
2. [构建与运行](#2-构建与运行)
3. [分层架构](#3-分层架构)
4. [目录结构](#4-目录结构)
5. [类清单](#5-类清单)
6. [类之间的关系](#6-类之间的关系)
7. [关键约定](#7-关键约定)
8. [已知遗留与未完成](#8-已知遗留与未完成)

---

## 1. 项目速览

| 项 | 内容 |
| --- | --- |
| 语言 / 标准 | C++20（`CMAKE_CXX_STANDARD 20`） |
| UI 框架 | Qt 6 Widgets，链接 `Qt::Core / Gui / Sql / Widgets` |
| 构建系统 | CMake ≥ 3.16 + `qt_add_executable`，AUTOUIC / AUTOMOC / AUTORCC |
| 数据库 | MySQL，`QMYSQL` 驱动；两张业务表 `Taoist_temple_user`、`Function_menu` |
| 缓存 | Redis（redis-plus-plus 静态链接），缓存管理端列表数据、路由与登录会话；不可用时自动降级为 MySQL 直查 |
| 界面描述 | `.ui` XML（uic 生成 `ui_*.h`）+ `.qrc` 资源 + 一份全局 `style.css` |
| 设计模式 | CRTP 单例（`Singleton<T>`）、分层 Service/Dao、Qt 信号槽、Model/View + 自定义委托 |
| 会话与权限 | `ContextHolder` 全局单例，普通用户在管理模块只读、导航菜单也按角色过滤，超管才可写并可看全部菜单 |

**主要功能**：登录 / 注册 / 找回密码（含用户名敏感词校验）、由数据库菜单表驱动的动态左侧导航与面包屑、用户管理（分页 / 组合查询 / 排序 / 新增 / 批量停用 / 编辑）、角色管理（分页 / 新增 / 编辑 / 停用 / 分配用户）、菜单管理（树形查询 / 增删改 / 批量删除）、部门管理（三级部门树 / 增删改 / 批量删除，只允许删叶子）、充值模拟支付、个人中心（资料 / 头像裁剪）、帮助中心。

---

## 2. 构建与运行

### 2.1 环境

- MSVC（本机 14.44）+ Windows SDK 10.0.26100.0 + Ninja
  - 本机 SDK 装在 **`D:\Windows Kits\10`**（不是默认的 `C:\Program Files (x86)\Windows Kits\10`）。手工设 `INCLUDE`/`LIB` 指错盘会报 `fatal error C1083: 无法打开包括文件: "stddef.h"`，且所有 TU 一起挂，容易误判成代码问题。
- Qt 6.11.1 `msvc2022_64`（`CMAKE_PREFIX_PATH` 指向它）
- MySQL 客户端库（用于自行编译 `QMYSQL` 插件）
- `CMakePresets.json` 里有一个隐藏预设 `Qt`，从环境变量 `QTDIR` 取 `CMAKE_PREFIX_PATH`；`qt.cmake` 为 Qt < 6.3 / < 6.0 提供 `qt_standard_project_setup` / `qt_add_executable` 的兼容宏。

### 2.2 构建命令

```bash
# 配置（Ninja + MSVC，路径按本机实际安装位置调整）
cmake -S . -B out/build/debug -G Ninja -DCMAKE_BUILD_TYPE=Debug \
      -DCMAKE_PREFIX_PATH="D:/Qt/6.11.1/msvc2022_64"

# 编译
cmake --build out/build/debug

# 运行
out/build/debug/HdyStudentManager.exe
```

> 旧版 README 里的 `qmake` / `make` 已不适用，本项目是 CMake 工程。

**本机已知构建坑**：`vcvars64.bat` 依赖 `reg.exe`，会被安全策略拦截。可改用「手动设 `INCLUDE` / `LIB` / `PATH` + 直接调用 Ninja」的方式增量构建；`INCLUDE` 需 MSVC `include` 与 SDK `ucrt/um/shared/winrt`，`LIB` 需 MSVC `lib\x64` 与 SDK `ucrt\x64`、`um\x64`，`PATH` 需加 MSVC `bin\Hostx64\x64`、Qt `bin` 与 SDK `bin\x64`。

`CMakeLists.txt` 末尾有一段**必须保留**的逻辑：用 `file(GLOB_RECURSE)` 收集全部项目 `.h/.hpp`，通过 `OBJECT_DEPENDS` 挂到每个 `.cpp` 上。原因是中文版 `cl.exe` 的 `/showIncludes` 输出 GBK，与 Ninja `rules.ninja` 里 UTF-8 的 `msvc_deps_prefix` 对不上，导致 Ninja 采集不到头文件依赖（`-t deps` 恒为 `#deps 0`）。后果是改 `.h` 不触发重编，不同 `.obj` 对同一类的 `sizeof` 认知不一致 → `new T` 按旧大小分配、构造函数按新大小写 → 堆越界。**新增 `.h/.hpp` 后需重新 configure 一次**。

### 2.3 QMYSQL 驱动

Qt 默认不带 MySQL 驱动，需要自行编译（原 README 记录的步骤，按 Qt 6 的 CMake 方式整理）：

1. 打开 Qt 安装目录下 `Src\qtbase\src\plugins\sqldrivers` 的 CMake 工程；
2. 让构建能找到 MySQL 客户端库，例如在 `CMakeLists.txt` 里加
   `list(APPEND CMAKE_PREFIX_PATH "D:/Users/MySQL8.4.7")`；
3. Configure + Build，把生成的 `qsqlmysql.dll`（及依赖的 `libmysql.dll`）复制到 Qt 的 `plugins\sqldrivers`。

### 2.4 数据库与配置

- 连接参数在 `Dao/SqlConnection.hpp` 的 `getConnection()` 中**硬编码**（host / port / 库名 / 账号 / 明文口令），各 Dao 方法以 `const QSqlDatabase& con = getConnection()` 作为尾参默认值。测试 DAO 逻辑时显式传入 `QSQLITE :memory:` 连接即可绕开远程 MySQL。
- `config.ini` 的 `[app] profile` 指定头像文件目录；`[redis]` 段控制缓存：`enabled` / `host` / `port` / `password` / `ttl`（列表缓存秒数，0=不过期），由 `Config` 封装 `QSettings` 读写。登录会话按 Redis 默认配置不设过期时间，与 `ttl` 无关。
- `Resource.qrc` 登记 25 项资源（图标 / 验证码底图 / `qss/style.css`），访问前缀为 `:/Resources/...`；`main.cpp` 启动时读 `:/Resources/qss/style.css` 设为全局样式表。`Resources/` 下不再有未登记进 qrc 的孤儿文件，qrc / 源码引用 / 磁盘文件三方一一对应（`out/_rescheck/check_resources.py` 可复查）。

### 2.5 Redis 缓存层

- 依赖：hiredis + redis-plus-plus 已编译在 `D:\md\redis\install`（x64，Debug/Release 都装了）。`CMakeLists.txt` 加 `CMAKE_PREFIX_PATH=D:/md/redis/install` 后 `find_package(hiredis/redis++ CONFIG REQUIRED)`，**链接 `redis++::redis++_static`**（静态版，exe 不用带 `redis++.dll`）。换机器先按 `D:\md\redis\rebuild_x64.bat` 重编这套库。
- `Common/Redis/RedisCache.h/.cpp` 是进程级单例，内部持有一个线程安全的 `sw::redis::Redis`（自带连接池，size=4）。**redis++ 头文件只在 .cpp 里 include**，避免污染全项目 TU（本项目改 `.h` 会触发全量重编）。
- `Common/Redis/CacheCodec.hpp` 负责 key 生成与实体 JSON 编解码：`User` / `Role` / `Menu`（递归 children）/ `RouterVo`（递归 children + meta）。key 统一前缀 `hdysm:v1:<空间>:<参数hash>`，参数里空格/中文经 MD5 变成合法 key。注意 `MetaVo` 反序列化必须默认构造后直接赋值，不能走 `MetaVo(title, link)` 构造（它会把 link 再补一次 `/`）。
- **铁律：Redis 只是加速，不是依赖。** 构造时 ping 失败、get/set/del 抛异常、JSON 解析失败，全部退回"当 miss 走 MySQL"，业务层完全无感：Redis 挂掉 = 每次都 miss = 等同于引入缓存之前的行为。`enabled=false` 可一刀切关掉。
- 缓存范围：`UserService` 的 `UserList / search_users / search_users_page / search_users_count`、`RoleService` 的 `search_roles_page / count`、`MenuService` 的 `GetMenuList / GetAllMenus / GetMenuTree / GetRoutersByUserId`。查询条件（含 `maxCount()`）参与 key，避免超管与普通用户互相看到对方的缓存。
- 失效：写操作成功后按命名空间 `SCAN + DEL`（不用 `KEYS`，避免阻塞 Redis）。`invalidateUsers()` / `invalidateRoles()` 会连 `router:` 一起清（角色或权限变了导航必须重算），`invalidateMenus()` 清 `menu:` + `router:`。列表缓存有 TTL 兜底（默认 300s），防某个写路径漏失效导致永久脏读。
- 登录会话：`LoginPage` 登录成功后 `saveSession(userId, {userId,userName,nickName,remark,loginTime})`，按 Redis 默认配置**不设过期**；`MainWindow` 退出登录时 `clearSelf()` + `clearSession()`，顺带修掉了原来"退出后 ContextHolder 仍留着上个账号"的遗留问题。

---

## 3. 分层架构

### 3.1 层次总图

```mermaid
flowchart TB
    subgraph L0["① 入口与窗口外壳"]
        MAIN["main.cpp<br/>QApplication + 全局 QSS"]
        MW["MainWindow<br/>QStackedWidget：登录页 / 主页"]
    end

    subgraph L1["② 业务界面层 Module/"]
        LOGIN["LoginPage"]
        HOME["HomePage + Home"]
        PERSONAL["PersonallnfoPage · HelpCenter"]
        FUNC["UserMgrPage · MenuMgrPage · RoleMgrPage · DeptMgrPage · Replenishing"]
        DLG["UserAddDlg · MenuAddDlg · RoleAddDlg · DeptAddDlg<br/>（新增/修改共用）· PayDlg"]
    end

    subgraph L2["③ 横切基础设施 Common/ + ContextHolder"]
        CTX["ContextHolder<br/>会话 / 身份 / 权限闸门"]
        WIDGETS["Widgets：Navigation · BreadcrumbBar<br/>MsgBox · PagingDevice · AvatarChoose ..."]
        INfra["Delegate · Notify · Utils<br/>Config · Base · Constants"]
        COAT["Coating · NotifyTipManager<br/>（全局单例遮蔽层 / 通知）"]
    end

    subgraph L3["④ 服务层 Service/"]
        US["UserService"]
        MS["MenuService"]
        DS["DeptService"]
    end

    subgraph L4["⑤ 数据访问层 Dao/"]
        UD["UserDao"]
        MD["MenuDao"]
        DD["DeptDao"]
        SQL["SqlBuilder.hpp · DatabaseMap<br/>SqlConnection.hpp"]
    end

    subgraph L5["⑥ 领域模型 Domain/"]
        ENT["Entity：User · Menu · Role"]
        VO["Vo：RouterVo · MetaVo"]
    end

    DB[("MySQL<br/>Taoist_temple_user / Function_menu")]

    MAIN --> MW
    MW --> LOGIN
    MW --> HOME
    HOME --> PERSONAL
    HOME --> FUNC
    FUNC --> DLG

    LOGIN -.-> CTX
    FUNC -.-> CTX
    HOME -.-> WIDGETS
    LOGIN -.-> INfra
    DLG -.-> COAT

    LOGIN --> US
    PERSONAL --> US
    HOME --> MS
    FUNC --> US
    FUNC --> MS
    DLG --> US
    DLG --> MS

    US --> UD
    MS --> MD
    UD --> SQL
    MD --> SQL
    UD --> DB
    MD --> DB
    UD -.-> ENT
    MS -.-> VO
    MD -.-> ENT
```

### 3.2 依赖规则

| 层 | 允许依赖 | 不允许 |
| --- | --- | --- |
| ① 入口 / 外壳 | ②、③（`MainWindow.h` 另有一处未使用的 `Service/UserService.h` include，属历史遗留） | 直接写 SQL / 调 Dao |
| ② 界面 | ③、④（Service）、⑤（实体 / VO，用于传参） | 直接写 SQL、直接调 Dao |
| ③ 横切 | Qt、⑤（只读实体） | 依赖某个具体业务界面 |
| ④ Service | ⑤、Dao、`ContextHolder` | 依赖界面类 |
| ⑤ Dao | `SqlBuilder`、`DatabaseMap`、⑤ | 依赖 Service / 界面 |
| ⑥ Domain | Qt 基础类型、`Config`（头像路径） | 依赖任何上层 |

依赖方向严格自上而下，全项目**没有头文件循环包含**；`ContextHolder.h` 用 `struct User;` 前向声明切断与 `User.hpp` 的环。

> 注意 `ContextHolder` 虽然放在根目录，但按职责属于③横切层：它是 UI 与 Service 共用的身份/权限单一来源。

---

## 4. 目录结构

```
HdyStudentManager/
├── CMakeLists.txt              # 构建入口：qt_add_executable + OBJECT_DEPENDS 依赖补丁
├── CMakePresets.json / CMakeUserPresets.json / qt.cmake   # Qt 预设与低版本兼容宏
├── main.cpp                    # QApplication、加载全局 QSS、showMaximized MainWindow
├── MainWindow.h/.cpp/.ui       # 顶层窗口外壳，QStackedWidget 两页（登录 / 主页）
├── ContextHolder.h/.cpp        # 全局会话 + 身份/权限静态 API（横切层）
├── config.ini / Resource.qrc / HdyStudentManager.rc / *.ico
│
├── Common/                     # ② 横切基础设施（被所有层复用）
│   ├── Base/
│   │   ├── Singleton.hpp       # CRTP 单例模板
│   │   ├── SensitiveWords.hpp  # 内存敏感词库 + 检测/脱敏 API（header-only）
│   │   └── Defer.hpp           # 作用域守卫（当前未使用）
│   ├── Config/Config.h/.cpp    # QSettings 封装，读写 config.ini / 头像目录
│   ├── Constants/UserConstant.hpp  # 菜单类型与 ID 段位常量
│   ├── Utils/
│   │   ├── StringUtils.h/.cpp  # URL / 密码强度 / 首字母大写
│   │   ├── Utils.h/.cpp        # 阴影、QModelIndex 祖先判定、编译期 OptionHash
│   │   ├── CaptchaMaker.h/.cpp # 字符 / 四则运算验证码 + 随机账号
│   │   └── Coating.h/.cpp      # 半透明遮蔽层 + 弹窗宿主（单例）
│   ├── Delegate/               # 三个 QStyledItemDelegate
│   │   ├── NavTreeDelegate.*   # 导航树自绘（当前未挂载）
│   │   ├── MappingDelegate.*   # 值 → 圆角状态胶囊
│   │   ├── ButtonDelegate.*    # 操作列图标按钮组：格子按按钮数均分，发 clicked(index, buttonIndex)
│   │   └── TreeCheckDelegate.h # 树形表格批量勾选：原生复选框跟缩进走，整格可点
│   ├── Notify/
│   │   ├── NotifyTipBox.*      # 单条顶部通知（含 TipData）
│   │   └── NotifyTipManager.*  # 通知队列 + 定位（单例）
│   └── Widgets/                # 自定义控件（多数由 .ui 提升使用）
│       ├── ClickLabel.* / HoverButton.* / ComboBox.* / IconButton/  # IconButton 当前无页面使用
│       ├── PermissionCombo.hpp # 权限标识下拉框共用填充/回填/取值工具
│       ├── MsgBox/             # 无边框确认框 + Ok_clicked
│       ├── NavigationMenu/     # Navigation：QTreeView 导航树
│       ├── Breadcrumb/         # BreadcrumbBar：路径面包屑
│       ├── AvatarChoose/       # AvatarChoose(窗口) + AvatarChooseBox(裁剪画板)
│       ├── PagingDevice/       # 分页条
│       ├── Authentication/     # 超管写操作的密码验证弹窗 + 会话级验证状态
│       └── FloatingLayout/     # 流式布局（未加入 CMake，未使用）
│
├── Domain/                     # ⑥ 领域模型（全是 struct，header-only）
│   ├── Entity/User.hpp / Menu.hpp / Role.hpp / RoleMenu.hpp
│   │                            # Role：表 `role`；RoleMenu：表 `role_menu` 的 (role_id, menu_id) 对
│   └── Vo/RouterVo.hpp / MetaVo.hpp
│
├── Dao/                        # ⑤ 数据访问层
│   ├── SqlConnection.hpp       # getConnection()：QMYSQL 连接参数
│   ├── SqlBuilder.hpp          # 参数化 SELECT/UPDATE/DELETE/INSERT 构建器
│   ├── DatabaseMap.h/.cpp      # QSqlQuery 行 → User / Menu / Role 的映射
│   ├── UserDao.h/.cpp
│   ├── MenuDao.h/.cpp
│   ├── RoleDao.h/.cpp          # 角色表 SQL（反引号表名，手写参数化 SQL）
│   ├── RoleMenuDao.h/.cpp      # role_menu 关联表；新增角色时与 role 表同事务写入
│   └── RoleUserDao.h/.cpp      # role_user 关联表；分配角色时与 user.remark 同事务写入
│
├── Service/                    # ④ 服务层（业务校验 + 权限兜底）
│   ├── UserService.h/.cpp
│   ├── MenuService.h/.cpp
│   └── RoleService.h/.cpp      # 角色业务校验 + 内置超管角色保护
│
├── Module/                     # ② 业务界面层
│   ├── Login/LoginPage.*                       # 登录 / 注册 / 找回密码
│   ├── Home/
│   │   ├── HomePage.* / Home.*                 # 主框架 / 首页占位内容
│   │   ├── Personallnfo/PersonallnfoPage.*     # 个人中心
│   │   └── HelpCenter/HelpCenter.*             # 帮助与反馈
│   └── FunctionMenu/               # 目录分级与 Function_menu 表一级菜单一一对应
│       ├── Manage/                 # 一级「管理」(function_id=1, D 目录)
│       │   ├── UserMgrPage/
│       │   │   ├── UserMgrPage.*                # 用户列表（含文件内 CheckBoxDelegate）
│       │   │   └── AddUser/UserAddDlg.*         # 新增 / 修改共用（setUser 切态）
│       │   ├── MenuMgrPage/
│       │   │   ├── MenuMgrPage.*
│       │   │   └── AddMenu/MenuAddDlg.*         # 新增 / 修改共用（setEditMenu 切态）
│       │   ├── RoleMgrPage/
│       │   │   ├── RoleMgrPage.*                # 角色列表（复用用户管理布局）
│       │   │   └── AddRole/
│       │   │       ├── RoleAddDlg.*             # 新增 / 修改共用（setRole 切态）
│       │   │       └── AssignRole/AssignRole.*  # 按角色分配用户（勾选 + 差异提交）
│       │   ├── DeptMgrPage/                     # 一级「管理」下的部门管理（function_id=58）
│       │   │   ├── DeptMgrPage.*                # 三级部门树：搜索/筛选/增删改/展开折叠
│       │   │   └── AddDept/DeptAddDlg.*         # 新增 / 修改共用（setEditDept 切态）
│       │   └── PostMgrPage/                     # 一级「管理」下的岗位管理（占位，待实现）
│       ├── Replenishing/           # 一级「充值」(function_id=2)
│       │   ├── Replenishing.*                  # 充值金额选择
│       │   └── PayDlg.*                        # 模拟支付三页
│       ├── Help/                   # 一级「帮助」(function_id=3)，占位
│       ├── Setting/                # 一级「设置」(function_id=4)，占位
│       └── Community/              # 一级「社区」(function_id=5)，占位
│
└── Resources/                  # 图标 svg / jpg / gif / png / webp
    └── qss/style.css           # 全局样式表
```

---

## 5. 类清单

### 5.1 入口、窗口与业务界面（`Module/` 与根目录）

| 类 | 基类 | 文件 | 职责 |
| --- | --- | --- | --- |
| `MainWindow` | `QWidget` | `MainWindow.*` | 顶层窗口；`stackedWidget` 在登录页与主页间切换；**登录成功后才 `make_unique<HomePage>` 并加载路由**，退出后下次登录重建 |
| `LoginPage` | `QWidget` | `Module/Login/LoginPage.*` | 登录/注册/找回密码三面板；校验账号密码与验证码，成功后写 `ContextHolder::setSelf` 并 `emit sig_login_finished` |
| `HomePage` | `QWidget` | `Module/Home/HomePage.*` | 主框架：导航、面包屑、头像菜单、内容区 `QStackedWidget Content` 路由分发 |
| `Home` | `QWidget` | `Module/Home/Home.*` | 内容区首页占位（搜索框 + 标题），无业务逻辑 |
| `PersonallnfoPage` | `QWidget` | `Module/Home/Personallnfo/*` | 个人中心：查看/修改昵称、性别、生日、手机号、头像 |
| `HelpCenter` | `QWidget` | `Module/Home/HelpCenter/*` | 帮助与反馈静态页，无业务槽 |
| `UserMgrPage` | `QWidget` | `Module/FunctionMenu/Manage/UserMgrPage/UserMgrPage.*` | 用户分页列表、组合查询、排序、新增、单条/批量删除、进入编辑弹窗 |
| `UserAddDlg` | `QWidget` | `.../Manage/UserMgrPage/AddUser/UserAddDlg.*` | 用户新增 / 修改**共用**表单：`setUser(nullptr)` 新增（昵称/密码必填，**账号整行隐藏**，由 Service 生成 12 位随机号），`setUser(用户)` 修改（账号只读展示、密码禁用）；角色下拉 = `role` 表三档内置角色（普通用户 / 超级管理员 / 教职员工，`itemData` 存角色名，编辑自定义角色时追加一项原样保留）；按态走 `insertUser` / `updateUser`（内部同事务写 `role_user`），发 `sig_saved()` |
| `MenuMgrPage` | `QWidget` | `.../Manage/MenuMgrPage/MenuMgrPage.*` | 菜单树查询、增删改入口、批量删除（只允许勾选叶子）、展开/收起 |
| `MenuAddDlg` | `QWidget` | `.../Manage/MenuMgrPage/AddMenu/MenuAddDlg.*` | 菜单新增 / 修改**共用**表单：`setMenus(树/父菜单)` 新增、`setEditMenu(菜单)` 修改（ID 与上级菜单锁定）；按态走 `insertMenu` / `updateMenu`，发 `sig_saved()` |
| `Replenishing` | `QWidget` | `.../Replenishing/Replenishing.*` | 金额选择，弹 `PayDlg` |
| `PayDlg` | `QWidget` | `.../Replenishing/PayDlg.*` | 支付方式 → 二维码 → 成功三页模拟支付；`hideEvent` 发 `finished()` |
| `RoleMgrPage` | `QWidget` | `Module/FunctionMenu/Manage/RoleMgrPage/RoleMgrPage.*` | 角色列表：分页 / 组合查询 / 排序 / 批量停用 / 增删改入口；布局与委托复用 `UserMgrPage` |
| `RoleAddDlg` | `QWidget` | `.../Manage/RoleMgrPage/AddRole/RoleAddDlg.*` | 角色新增 / 修改**共用**表单：`setRole(nullptr / 角色)` 切态；内置超管角色的名称/标识/状态置只读；按态走 `insertRole` / `updateRole`，发 `sig_saved()` |
| `DeptMgrPage` | `QWidget` | `Module/FunctionMenu/Manage/DeptMgrPage/DeptMgrPage.*` | 三级部门树（总公司 ID 1 / 分公司 2-50 / 大型部门 51+）：全量树常驻内存，搜索筛选纯内存；行内新增下级/修改/删除 + 批量删除，删除是伪删除且**只允许叶子节点**（有下级一律拒绝）；新增弹窗的「显示顺序」自动编号并锁成只读 |
| `DeptAddDlg` | `QWidget` | `.../Manage/DeptMgrPage/AddDept/DeptAddDlg.*` | 部门新增 / 修改**共用**表单：`setDepts(树)` / `setCreateUnder(父)` 新增、`setEditDept(部门)` 修改（上级锁定）；按态走 `insertDept` / `updateDept`，发 `sig_saved()` |
| `CheckBoxDelegate` | `QStyledItemDelegate` | `UserMgrPage.cpp`、`RoleMgrPage.cpp` 各自**局部类** | 批量选择独立列（75px）的居中复选框，用 `kCheckRole / kIdRole` 自定义 role。cpp 内类无法跨 TU 复用，两个页面各有一份 |
| `TreeCheckDelegate` | `QStyledItemDelegate` | `Common/Delegate/TreeCheckDelegate.h`（header-only） | 树形表格（菜单 / 部门）的批量勾选：复选框交给 Qt 按 `CheckStateRole` 原生绘制，位置跟着缩进走；只把点击热区扩大到整格，且只对带 `ItemIsUserCheckable` 的行响应（页面只给叶子节点加这个标记） |

### 5.2 全局会话

| 类 | 基类 | 文件 | 职责 |
| --- | --- | --- | --- |
| `ContextHolder` | `Singleton<ContextHolder>` | `ContextHolder.*` | 唯一状态 `shared_ptr<User> m_user`；统一提供 `superAdminRole / isSuperAdminRole / isLoggedIn / isSuperAdmin / isSelf / selfId / requireSuperAdmin / confirmSuperAdminWrite / confirmSuperAdminWriteAsync`，`getSelf()` 仅在读写具体字段时用。`confirmSuperAdminWriteAsync(action, context, onAccepted, job, done)` 先过 `Authentication::requireVerify`（本次登录没验过就弹密码框），再弹 `MsgBox::Warning` 警告确认：点确定立即 `onAccepted`（关原弹窗），`job` 丢线程池写库，`done` 回 GUI 线程弹结果；取消不执行。`setSelf()` / `clearSelf()` 会重置验证状态 |
| `Authentication` | `QWidget`（`Singleton` 风格复用单实例） | `Common/Widgets/Authentication/` | 超管写操作的身份验证弹窗 + 「一次登录验一次」的会话状态（只在内存，不落盘、不进 Redis）。静态闸门 `requireVerify(action, context, onPassed)`：已验证同步放行返回 `true`，未验证弹框返回 `false`、验证通过后回调；`runVerifiedWrite(...)` 是给「自弹 MsgBox 再 `AsyncDb::run`」的页面的包装版，签名与 `AsyncDb::run` 一致。密码比对与登录页同口径（明文），但**不查库**：先比内存值，对不上再查 `UserService::UserList()` 的用户列表缓存并纠正内存。个人中心改自己资料、注销账号**不接**这道闸门 |
| `AsyncDbTask.hpp` | header-only 工具 | `Common/Utils/AsyncDbTask.hpp` | 全项目所有数据库操作的唯一异步入口：`AsyncDb::run`（写）、`AsyncDb::query<T>`（读）、`AsyncDb::Serial`（请求代次）。job 在 `QThreadPool` 跑，结果用 `Qt::QueuedConnection` 投回 context 所在线程；异常统一转结果，context 析构自动丢弃回调 |

### 5.3 服务层与数据访问层

| 类 / 函数 | 基类 | 文件 | 职责 |
| --- | --- | --- | --- |
| `UserService` | `Singleton<UserService>` | `Service/UserService.*` | 用户查询/分页（超管不限条数，普通用户 500）/登录页注册/管理端新增/改密/个人资料修改/注销/停用/编辑；校验、敏感词约束与权限兜底 |
| `MenuService` | `Singleton<MenuService>` | `Service/MenuService.*` | 菜单树组装、`Menu → RouterVo` 转换、增删改校验；删除（单条 / 批量 `DeleteMenus`）只允许叶子，先查库有无子菜单 |
| `DeptService` | `Singleton<DeptService>` | `Service/DeptService.*` | 部门树组装、三级 ID 段分配（`1 / [2,50] / [51,max]`）、`ancestors` 维护、显示顺序 `order_num` 自动推导（同级最大 +1，含已伪删除行）、单层父节点校验、叶子节点伪删除（`deleteDept` / 批量 `deleteDepts`，有下级整批拒绝）；所有方法可传显式 `QSqlDatabase` 便于 SQLite 测试 |
| `RoleService` | `Singleton<RoleService>` | `Service/RoleService.*` | 角色查询/分页（超管不限条数，普通用户 500）/新增/修改/停用；唯一性校验、内置超管角色保护、写操作超管兜底 |
| `UserDao` | `Singleton<UserDao>` | `Dao/UserDao.*` | 用户表全部 SQL |
| `MenuDao` | `Singleton<MenuDao>` | `Dao/MenuDao.*` | 菜单表全部 SQL、`NextFreeId` 分配 ID、`hasChildren()` 数据库口径的「有没有子菜单」（删除前的硬校验） |
| `DeptDao` | `Singleton<DeptDao>` | `Dao/DeptDao.*` | `dept` 表全部 SQL：全量查询 / 按 ID / 按名 / 段内 `NextFreeId` / 插入 / 修改 / 批量伪删除（同事务） |
| `RoleDao` | `Singleton<RoleDao>` | `Dao/RoleDao.*` | 角色表 SQL；表名 `` `role` `` 是 MySQL 关键字，手写参数化 SQL（不走 `SqlBuilder`）。`role_menu` 接口保留为兼容委托 |
| `RoleMenuDao` | `Singleton<RoleMenuDao>` | `Dao/RoleMenuDao.*` | `role_menu` 关联表；`insertRoleWithMenus()` 在同一事务内写 `role` + `role_menu`，`replacePairs()` 覆盖写授权 |
| `RoleUserDao` | `Singleton<RoleUserDao>` | `Dao/RoleUserDao.*` | `role_user` 关联表；`assignUsersToRole()` 只接收 toAdd / toRemove 差异集合，在同一事务内更新 `role_user` 与 `Taoist_temple_user.remark`，写入前先删用户旧绑定保证单角色；两集合都空时不发 SQL。另有 `insertUserWithRole()` / `updateUserWithRole()` / `registerUserWithRole()` 三个组合写入口（user 表 + `role_user` 同事务），统一走 `bindRoleOfUserInTx()`：角色名回 `role` 表查 `role_id`，空角色名 = 普通用户 |
| `getConnection()` | 自由函数 | `Dao/SqlConnection.hpp` | 创建/复用 `QMYSQL` 连接，各 Dao 方法默认实参 |
| `orm::mysql::user::from` / `menu::from` / `role::from` / `dept::from` | 自由函数 | `Dao/DatabaseMap.*` | `QSqlQuery` 行 → `User` / `Menu` / `Role` / `Dept`（性别中文 ↔ qint8、`DATE` → `yyyy-MM-dd` 等转换） |
| `SqlConditions<Derived>` / `SqlSelectBuilder` / `SqlUpdateBuilder` / `SqlDeleteBuilder` / `SqlInsertBuilder` | CRTP 基类 | `Dao/SqlBuilder.hpp` | 参数化 SQL 构建：`whereEq / whereLike / whereLikeAny / whereBetween / orderBy / limit / offset / count()`，标识符白名单校验 |

### 5.4 领域模型（`Domain/`，均为 `struct`）

| 类型 | 文件 | 关键字段 |
| --- | --- | --- |
| `User` | `Domain/Entity/User.hpp` | `id / userName / nickName / password / gender / dateBirth / avatar / creationTime / creator / onlineTime / remark / phoneNumber / user_state / is_unsubscribe`；`avatarPixmap()` |
| `Menu` | `Domain/Entity/Menu.hpp` | `function_id / function_name / parent_id / order_num / path / component / is_frame / menu_type / is_visible / is_active / perms` + `children` |
| `Role` | `Domain/Entity/Role.hpp` | `role_id / role_name / role_key / role_sort / creation_time / creator / update_by / user_state / is_unsubscribe / remark`，字段均有默认初值；另有非数据库字段 `menu_ids`，新增角色时随对象传入，供 `RoleMenuDao` 一次性写 `role_menu` |
| `Dept` | `Domain/Entity/Dept.hpp` | `dept_id / dept_name / order_num / parent_id / ancestors / leader / phone / email / is_deleted / is_active / create_time / create_by / update_time / update_by / remark` + `children`（三级树，小型部门不入库） |
| `RoleMenu` | `Domain/Entity/RoleMenu.hpp` | `role_id / menu_id` 对应 `role_menu` 的联合主键；`fromIds()` 负责去重/排序/过滤非法 id，`toMenuIds()` 反查 ID 列表 |
| `RouterVo` | `Domain/Vo/RouterVo.hpp` | `name / path / rdeirct / component / hidden / meta / children`（前端路由 VO） |
| `MetaVo` | `Domain/Vo/MetaVo.hpp` | `title / link`，构造时规范化 link（空 → `/`，外链原样，其余补 `/`） |

> 前置声明这些类型必须写 `struct` 而不是 `class`（MSVC 装饰名区分 V/U，写错会 LNK2019）。

### 5.5 横切基础设施 `Common/`

| 类 | 基类 | 目录 | 职责 / 关键信号 |
| --- | --- | --- | --- |
| `Singleton<T>` | 模板 | `Base/` | `std::call_once` + `new T()`，返回裸指针、进程内不 delete |
| `SensitiveWords` | —（静态 API） | `Base/SensitiveWords.hpp` | 内存敏感词库：内置词表 + 运行时 `add/remove/reset`；`firstMatch/contains/matches/mask`，检测前归一化去空白与分隔符 |
| `Defer` | — | `Base/` | 析构执行 `std::function`（未使用） |
| `Config` | — | `Config/` | `QSettings` 封装；`instance()` **每次返回新的 `unique_ptr<Config>`**，不是单例 |
| `UserConstant` | struct | `Constants/` | `TYPE_DIR/TYPE_BUTTON/TYPE_MENU`、ID 段位常量 |
| `StringUtils` / `Utils` / `CaptchaMaker` | — | `Utils/` | 字符串校验 / 编译期哈希与阴影 / 验证码生成 |
| `Coating` | `QWidget` + `Singleton<Coating>` | `Utils/` | 半透明遮罩 + 弹窗宿主；`setViewPort()` / `popup()` / `dismiss()` / `currentPopup()`。遮罩挂在**视口的顶层窗口**上（不是页面本身），否则点左侧导航栏切页就能把它连弹窗一起藏掉；支持弹窗叠放（验证框盖在新增弹窗之上，收起后回退到下层还可见的那个）；显示期间挂应用级事件过滤器拦截焦点外逃；`setEscapeCloses(false)` 可禁止 Esc 收遮罩（身份验证用） |
| `NavTreeDelegate` | `QStyledItemDelegate` | `Delegate/` | 导航树自绘（**未挂载**） |
| `MappingDelegate` | `QStyledItemDelegate` | `Delegate/` | `addMapping()`，把状态值画成圆角胶囊 |
| `ButtonDelegate` | `QStyledItemDelegate` | `Delegate/` | 操作列按钮组：一个单元格 = 一个盒子，加几个按钮都行（1/2/3…），列宽按按钮数均分，图标居中留 2.5px 边距，文字作 tooltip；`signal clicked(const QModelIndex&, int)` |
| `NotifyTipBox` / `TipData` | `QWidget` / struct | `Notify/` | 单条通知；`signal disappeared(NotifyTipBox*)` |
| `NotifyTipManager` | `QObject` + `Singleton<...>` | `Notify/` | 通知队列与定位；`signal newNotifyTip`，`slot slot_newNotifyTip` |
| `ClickLabel` | `QLabel` | `Widgets/` | `clicked()` / `enter()` |
| `HoverButton` | `QPushButton` | `Widgets/` | 头像悬停按钮（**未使用**） |
| `ComboBox` | `QComboBox` | `Widgets/` | `QTreeView` 作下拉视图，点节点不收起 |
| `IconButton` | `QPushButton` | `Widgets/IconButton/` | 图标+文字重绘，`Q_PROPERTY(int spacing)`（管理页搜索按钮统一为纯文字后**暂无页面使用**，保留作通用控件） |
| `MsgBox` | `QWidget` | `Widgets/MsgBox/` | 确认框；`signal Ok_clicked()` |
| `Navigation` | `QTreeView` | `Widgets/NavigationMenu/` | 由 `RouterVo` 树建 `QStandardItemModel`；`routeChanged(...)` / `navigationChanged(...)` / `slot_clicked` |
| `BreadcrumbBar` | `QWidget` | `Widgets/Breadcrumb/` | `setCrumbs()`；`signal activated(int)`；内部 `CrumbLabel` |
| `AvatarChoose` | `QWidget` | `Widgets/AvatarChoose/` | 头像裁剪窗口；`sig_avatar_affirm(QPixmap&)` |
| `AvatarChooseBox` | `QWidget` | `Widgets/AvatarChoose/` | 裁剪画板；`pixmapChanged(const QPixmap)` |
| `PagingDevice` | `QWidget` | `Widgets/PagingDevice/` | 分页条；`signal pageChanged(int)` |
| `UploadFiles` | `QWidget` | `Widgets/UploadFiles/` | 文件上传弹窗：拖拽 / 选文件 / 选文件夹，选中即传；`signal uploaded(const QStringList& 目标路径)` |
| `UploadFileItem` | `QWidget` | `Widgets/UploadFiles/` | 上传队列的一行（图标 + 名 + 进度条 + 状态）；`finished(UploadFileItem*)` / `removed(UploadFileItem*)` |
| `FileTransfer` | `QObject` + `QRunnable` | `Utils/FileTransfer.h` | 单文件传输任务：64KB 分块、进度节流 256KB、可取消、重名自动加 `(n)`；`static uploadDir()` |
| `FloatingLayout` | `QWidget` | `Widgets/FloatingLayout/` | 自动换行流式布局（**未加入 CMake，未使用**） |

---

## 6. 类之间的关系

### 6.1 界面装配层次（谁创建谁）

```mermaid
flowchart TB
    APP["main.cpp"] --> MW["MainWindow"]
    MW -->|".ui 提升控件"| LP["LoginPage"]
    MW -->|".ui 提升控件"| HP["HomePage"]
    MW -->|"QStackedWidget"| SW1["LoginPageContainer / HomePageContainer"]

    HP -->|".ui 提升控件"| NAV["Navigation"]
    HP -->|".ui 提升控件"| CRUMB["BreadcrumbBar"]
    HP -->|".ui 提升控件"| CLICK["ClickLabel Head_portrait"]
    HP -->|".ui 提升控件"| HOMEC["Home"]

    HP -->|"QStackedWidget Content<br/>addPage&lt;T&gt;() 懒创建"| R["Replenishing"]
    HP --> UM["UserMgrPage"]
    HP --> MM["MenuMgrPage"]
    HP --> RM["RoleMgrPage"]
    HP -->|"未注册路由"| PH["占位 QWidget"]

    HP -->|"showPersonalPage&lt;T&gt;()<br/>unique_ptr 单槽位"| PI["PersonallnfoPage / HelpCenter<br/>（同时只存在一个）"]

    UM -->|"QPointer 观察 + Coating::popup<br/>setUser 切新增/修改态"| UUD["UserAddDlg"]
    UM -->|"子控件"| PAGER["PagingDevice"]
    MM -->|"Coating::popup<br/>setEditMenu 切态"| MAD["MenuAddDlg"]
    RM -->|"Coating::popup<br/>setRole 切态"| RED["RoleAddDlg（复用单实例）"]
    RM -->|"子控件"| RPAGER["PagingDevice"]
    R -->|"Coating::popup"| PAY["PayDlg"]
    PI -->|"Coating::popup"| AC["AvatarChoose → AvatarChooseBox"]
    UUD & MAD & RED & PAY & AC --> COAT["Coating（单例遮蔽层）"]
```

`.ui` 的自定义控件提升关系（`uic` 生成 `ui_*.h` 时把对应头文件 include 进来）：

| 宿主 `.ui` | 提升为 | 头文件 |
| --- | --- | --- |
| `MainWindow.ui` | `LoginPage`（`HomePage` 不再提升，改由 MainWindow 登录后代码创建） | `Module/Login/LoginPage.h` |
| `HomePage.ui` | `Navigation` / `BreadcrumbBar` / `ClickLabel` / `Home` | `Common/Widgets/...`、`Module/Home/Home.h` |
| `LoginPage.ui`、`PersonallnfoPage.ui` | `ClickLabel` | `Common/Widgets/ClickLabel.h` |
| `UserMgrPage.ui`、`RoleMgrPage.ui`、`MenuMgrPage.ui`、`DeptMgrPage.ui` | `MultiSelectComboBox`（筛选下拉，原生复选框多选） | `Common/Widgets/ComboBox.h` |
| `MenuAddDlg.ui` | `ComboBox` | `Common/Widgets/ComboBox.h` |
| `AvatarChoose.ui` | `AvatarChooseBox` | `Common/Widgets/AvatarChoose/AvatarChooseBox.h` |

**两级 `QStackedWidget`**：外层 `MainWindow::stackedWidget`（登录 ↔ 主页），内层 `HomePage::Content`（首页 + 动态业务页）。`HomePage::showPage()` 在 `setCurrentWidget` 前会检查 `indexOf(page) < 0` 并补 `addWidget`，避免内容区白屏。

### 6.2 三条核心链路

**① 启动 / 登录**

```
main() → 加载 :/Resources/qss/style.css → MainWindow 构造
   → NotifyTipManager::setViewPort(this) → 默认显示 LoginPageContainer
   → 此时不创建 HomePage，也没有加载任何路由（未登录态）
LoginPage::on_LoginBtn1_clicked()
   → UserService::searchUser_name() → UserDao::searchUser_name() → SELECT ... WHERE user_name=?
   → 校验密码 + 验证码 → ContextHolder::setSelf(user) → emit sig_login_finished()
MainWindow::enterHomePage()
   → unique_ptr 重建 HomePage（每次登录都新建，换账号不残留旧菜单）
   → HomePage 构造时 initNavigation() → MenuService::GetRouters()
     → 已登录，按当前用户 role + Function_menu.perms 过滤 → showHome()
   → addWidget 进 HomePageContainer 的布局 → AvatarChanged()
   → 把 NotifyTipManager 视口改回 MainWindow（HomePage 构造会抢走视口）
   → setCurrentWidget(HomePageContainer) → 弹「登录成功」
HomePage::sig_quit_login → MainWindow 切回 LoginPageContainer；下次登录再重建主页
```

**② 菜单驱动路由（含按角色过滤）**

```
已登录 → MenuDao::GetMenuListByUserId(nullptr, selfId)：
    可读全部菜单（remark=超级管理员/教职员工，或绑定 role_key=admin/teacher）
        → 全部 is_active=1 菜单；teacher 只读，写操作仍由 isSuperAdmin() 拦截
    普通用户 → 按 Function_menu.perms 直接判定，不再要求 role_menu 逐项命中：
              perms != admin 的菜单全部可见（当前共 10 项 common 菜单）
              perms = admin 的菜单及其整棵子树不可见
              （角色管理 52 / 系统管理 53 / 日志管理 54
                + 登录日志 251 / 操作日志 252，这三项子是跟随父节点一起被摘的）
              通用兜底：若以后 admin 父节点下仍有 common 子节点，
                        复制并提升 parent_id=0 为一级，避免整段丢失
    role_user 用于识别绑定了 admin / teacher 角色的用户（两者均可读全部菜单）
未登录 → MenuDao::GetMenuTree()（保持原全量行为，供登录页/自测使用）
   → MenuService::setChild() 建 Menu 树 → BuildMenus() 转 RouterVo/MetaVo 树
   → Navigation::setRouterVo() 建 QStandardItemModel（RouterVo 存 Qt::UserRole）
点击节点 → Navigation::routeChanged(chain) → HomePage::slot_route_changed()
   → 外链(http) → QDesktopServices::openUrl，内容区不动
   → 首页路径 → showHome()
   → 其它 → normalizeRoute() → Utils::OptionHash 编译期哈希分派：
        /system/Replenishing        → Replenishing
        /system/management/user     → UserMgrPage
        /system/management/menu     → MenuMgrPage
        /system/management/role     → RoleMgrPage（另有 /system/role 等别名，
                                       default 里对含 "role" 的路径做兜底）
        /system/management/dept     → DeptMgrPage（default 里对含 "dept" 的路径兜底）
        default                     → addPlaceholderPage() 占位页
   → showPage() + updateBreadcrumb() → BreadcrumbBar::setCrumbs()
```

已注册路由与页面类一一对应，页面按 `key = 规范化路径` 缓存在 `m_pages`，**懒创建、复用不重复 new**。新增业务页 = 写界面类 + 在 `pageForRoute()` 的 `switch` 里加一个 `case`。**菜单表 `Function_menu` 里必须存在 `is_active=1` 的对应记录**，否则导航里根本看不到入口。

**④ 角色管理链路（与用户管理同构，多一层内置角色保护）**

```
RoleMgrPage 构造 → 复用 UserMgrPage 的四段式布局 + CheckBoxDelegate
   → RoleService::search_roles_page/count → RoleDao（表 `role`，反引号）
   → 列表 11 列：选择/ID/角色名称/权限标识/显示排序/创建时间/创建者/更新者/状态/备注/操作
新增 → requireSuperAdmin → RoleAddDlg::setRole(nullptr) → confirmSuperAdminWriteAsync
   → 点确定立即 close() 弹窗；checkedMenuIds() 先在 UI 线程取好，
     job 在线程池里跑 RoleService::insertRole（role + role_menu 同事务），
     done 回 GUI 线程弹成功/失败通知并 emit sig_saved()
   → 显示排序默认 = RoleService::search_roles_count()（全表，不受搜索/筛选影响）+ 1，
     夹到 [1,255]（role_sort 是 quint8），用户仍可手动改
   → 权限标识用 QComboBox 选 common / admin / teacher（data 才是写库值，防手输错字）
   → RoleAddDlg 把 checkedMenuIds() 填进 Role::menu_ids
   → RoleService::insertRole 按 role_key + perms 过滤 menu_ids
   → RoleMenuDao::insertRoleWithMenus：事务内 RoleDao::insert_role（回填自增 id）
     + RoleMenu::fromIds() 批量 INSERT role_menu
修改 → requireSuperAdmin → RoleAddDlg::setRole(角色) → confirmSuperAdminWriteAsync
   → 点确定立即 close()；checkedMenuIds() 先在 UI 线程取好，job 丢线程池
   → RoleService::updateRole(role, menuIds) 按「修改后的 role_key」过滤勾选
   → RoleMenuDao::updateRoleWithMenus 同一事务：RoleDao::update_role + 覆盖写 role_menu
   → 角色名与权限标识唯一性校验、系统角色（admin / teacher）只读保护
删除（单条/批量）→ requireSuperAdmin → confirmSuperAdminWriteAsync
   → 点确定后警告框立刻收起；批量模式同时退出，防止重复提交
   → 后台线程 RoleService::deleteRoleById → RoleMenuDao::deleteRoleWithMenus
     同一事务：role.user_state=0（伪删除）+ DELETE role_menu 全部授权对
   → 任一步失败全回滚，不会留下「角色停用了但授权还在」的脏数据
   → done 回 GUI 线程弹成功/失败通知并刷新列表，期间界面保持可交互
分配（操作列第 0 个按钮，图标已是 assign_roles.svg）
   → openAssignDlg(role) → requireSuperAdmin → AssignRole::setRole(role)
   → 一次后台查询取「全部用户」+「该角色已绑定的用户」，GUI 线程填 QTableView：
     勾选 = 已拥有该角色；未勾选 = 没有
   → 搜索框按昵称 / 账号过滤（打字即时生效，搜索按钮/回车也重新应用）：
     AssignFilterProxy 继承 QSortFilterProxyModel，只作用于视图，
     源 m_model 保持全量；搜索隐藏掉的行勾选状态不丢，保存仍按全量做差异
   → 筛选下拉「全部用户 / 已分配 / 未分配」按 m_initialChecked 快照判断，
     与文本搜索可组合；用快照而非当前勾选，是为了在「未分配」视图里勾人后
     该行不会当场消失。筛选全部在内存做，不查库
   → 弹窗用 m_initialChecked 存打开时的勾选快照：确定时当前勾选与快照做差，
     toAdd = 新增勾选、toRemove = 取消勾选；两者都空则直接返回，
     不弹确认框、不开事务、不发任何 SQL（"没改就不写库"）
   → 有变化才 confirmSuperAdminWriteAsync（超管确认后 close()），勾选项先在 UI 线程收集好
   → RoleService::assignUsersToRole(role, toAdd, toRemove)：
     按 role_key 映射 remark（admin→超级管理员 / teacher→教职员工 / 自定义→角色名），
     并禁止超管取消自己的 admin（否则系统再无超管）
   → RoleUserDao::assignUsersToRole 同一事务，只处理变化的用户：
     toAdd 先删其所有旧绑定再插新绑定（单角色）并同步改 user.remark；
     toRemove 删绑定并清空 remark（回落普通用户）；未变化的用户一行都不碰
   → 任一步失败整事务回滚；done 回 GUI 线程弹通知并 emit sig_saved()
   → 注意：写权限只认 remark，只改 role_user 不给任何实际权限，所以两个表必须一起改
   → 批量逐条捕获异常：系统角色不可删只记一条错误，其余角色继续删除
可读列表（QTreeView 菜单树）→ 下拉框当前 data → MenuService::GetAssignableMenuList(roleKey)
   → common 读 perms != admin 的 10 项；admin / teacher 读全部 15 项
   → 全部菜单都显示（含 admin 菜单），QStandardItemModel 按 parent_id 拼树，
     隐藏表头、默认展开全部，节点「勾选框 + 菜单名」，menu_id 藏在 Qt::UserRole
   → 勾选表示「该角色能否查看该菜单」；不可查看的项灰色且不可勾选
   → 下拉框 currentTextChanged → onKeyChanged() → 整棵树立刻按新标识重算勾选，
     切回 common 不会残留上一档的勾选
   → 权限字符旁 help.svg 问号图标：common可以读取部分菜单，teacher可以读取所有菜单，admin拥有所有权限
   → 勾选收集递归遍历整棵树（collectCheckedIds）
   → 修改态保存时 RoleService::setRoleMenus → RoleMenuDao::replacePairs 事务覆盖写 role_menu，
     按 perms 再过滤一遍防越权（新增态已随 insertRole 同事务写完，不再补写）
删除/批量删除 → requireSuperAdmin → Ok_clicked 静默兜底
   → RoleService::deleteRoleById → UPDATE `role` SET user_state = 0（伪删除）
```

**⑤ 管理端新增用户链路（与登录页 `register_user` 是两套）**

```
新增：on_Add_clicked → requireSuperAdmin → UserAddDlg::setUser(nullptr)（昵称/密码必填，账号行隐藏）
修改：操作列「修改」→ requireSuperAdmin → UserAddDlg::setUser(用户)（账号只读、密码禁用）
 → 字段校验通过 → confirmSuperAdminWriteAsync
   ├─ Authentication::requireVerify  ← 本次登录第一次写操作才弹，输登录密码，取消则什么都不做
   └─ MsgBox::Warning 警告确认，取消不写库
 → 点确定立即 close() 弹窗；线程池 UserService::insertUser / updateUser
   ← 超管兜底；账号为空则 CaptchaMaker::RandomAccount() 生成 12 位数字并查重重试；
     昵称/手机号唯一 + 格式校验
   ← resolveRoleName：下拉给的角色名回 `role` 表核对（必须存在且 user_state <> 0），
     返回库里的 role_name 写回 remark；空串 = 普通用户（落库写 NULL）
 → RoleUserDao::insertUserWithRole / updateUserWithRole   ← 同一事务，两张表一起写
   ├─ UserDao::insert_user / update_user   ← 全字段写入；空手机号/生日写 NULL；
   │                                          insert_user 用 lastInsertId 回填 user->id
   └─ bindRoleOfUserInTx(user->id, roleName) ← 角色名查 role_id，先删该用户旧绑定再插新绑定
 → done 回 GUI 线程弹通知（新增时提示里带生成的登录账号）→ sig_saved() → 重新查页刷新
```

> **用户 ↔ 角色必须两表同写**：`Taoist_temple_user.remark` 存角色名，是「能不能写」的唯一依据（`ContextHolder::isSuperAdmin/isTeacherRole` 只看它）；`role_user` 存 `role_id`，是「属于哪个角色」的归属，`MenuDao::GetMenuListByUserId` 会拿它兜底认 admin/teacher。只写 remark 不写 role_user，用户列表里看着是管理员、角色管理的「分配用户」里却找不到他；只写 role_user 不改 remark，又拿不到任何写权限。所以新增/修改用户、自助注册、角色分配、删除角色这五条路径全部在**同一事务**里成对更新。角色名到 `role_id` 一律回 `role` 表查（`RoleDao::search_by_name`），不在代码里写死 1/2/3 —— `role_id` 是自增的，写死迟早错位。

> 登录页 `register_user` 是「昵称当参数、随机生成 12 位账号」的自助注册；管理端 `insertUser` 也是同一套账号生成规则（`userName` 留空即生成），只是多带了角色与状态。**两个入口都不让人填账号**，避免自造账号、账号重名、账号带敏感词。账号唯一性在 `insertUser` 里直接查 Dao 重试 —— `UserService::search_user` 相关接口带有「必须 12 位」的登录页约束，不能拿来做生成后的校验。批量导入同理：模板没有账号列。自助注册走 `RoleUserDao::registerUserWithRole()`，`user` 与 `role_user(普通用户)` 同事务落库，不留下「有用户、无角色绑定」的残缺数据。

**③ 写操作与权限（以删除用户为例）**

```
UserMgrPage 操作列 ButtonDelegate::clicked(index, 2)
 → ContextHolder::requireSuperAdmin("删除用户")   ← UI 闸门，非超管弹 MsgBox 提醒并返回 false
 → MsgBox 确认 → Ok_clicked 回调内 isSuperAdmin() 二次兜底
 → AsyncDb::run(this, job, done)                  ← 写库丢 QThreadPool，界面不卡
   → UserService::delete_user_by_id(id)          ← Service 再校验 isSuperAdmin()
   → UserDao::delete_user_by_id(id)
   → UPDATE Taoist_temple_user SET user_state = 0 WHERE id = ?   ← 伪删除，整行保留
   ← done 回 GUI 线程弹通知 + on_searchBtn_clicked() 触发新一轮异步查询
```

`MenuMgrPage` 的增 / 改 / 删、`UserMgrPage` 的新增 / 修改 / 删除 / 批量删除、`RoleMgrPage` 的增删改走同一套「**UI 闸门 + 业务层静默拒绝**」双保险。超管的所有写操作在真正落库前还要过 `MsgBox::Warning` 警告确认，取消则不执行；管理端写操作走 `ContextHolder::confirmSuperAdminWriteAsync()`：点确定立即关掉原弹窗，写库交给 `QThreadPool`，期间界面照常操作，完成后用 `Qt::QueuedConnection` 把结果投回 GUI 线程再弹通知、刷新页面。角色批量删除在后台逐条捕获异常，内置系统角色不可删不影响其余角色。`UserAddDlg` 另把 `roleBox->setEnabled(isSuperAdmin())`，堵住普通用户改 `remark` 提权。

**所有数据库操作（读 + 写）统一走 `Common/Utils/AsyncDbTask.hpp`：**

- **写**：`AsyncDb::run(context, job, done)` —— 覆盖管理端增删改、登录页注册/找回密码、`PersonallnfoPage` 的昵称/性别/生日/手机号/头像修改。个人资料这类账号自身流程不走超管闸门，但也一样丢线程池。
- **读**：`AsyncDb::query<T>(context, job, done)` —— 覆盖登录查用户、找回密码查用户、用户/角色分页的 count 与 page、菜单全量树 + 筛选结果、角色弹窗的可读菜单 + 全部菜单 + 角色数、首页路由 `GetRouters()`。返回 `AsyncQueryResult<T>{ok, value, message}`，只有 `done` 回到 GUI 线程后才构造 `QStandardItem` / 填 model / `setRouterVo`。
- **请求代次**：`AsyncDb::Serial` —— 搜索框连打、快速翻页、权限下拉连切会发多个异步查询，每个 `done` 先比对 token，只接受最后一次结果，防止慢查询回包覆盖新数据。
- **生命周期**：`context` 一律传发起操作的页面/弹窗 `this`，对象析构后 Qt 丢弃尚未投递的回调；`job` 里只碰 Service / Dao / 实体，禁止碰 QWidget / QStandardItemModel，查询条件与菜单树勾选集合都在 UI 线程按值取好再传进去。

> 线程约束：`QSqlDatabase` 只能在创建它的线程使用，`getConnection()` 按线程 id 生成连接名，后台任务自带独立连接；`getConnection()` 同线程内复用已打开连接。

> 例外：`register_user` / `modify_password` 在登录页（未登录）调用，`modify_xxx` / `unsubscribe_self` 只允许改当前登录用户本人，`PersonallnfoPage` 改自己资料属账号自身流程 —— 这些都**不加**超管闸门。

### 6.3 信号槽关系总表

| 发送方 · 信号 | 接收方 / 位置 |
| --- | --- |
| `LoginPage::sig_login_finished` | `MainWindow::enterHomePage()` → 创建主页，构造时按当前账号加载路由、刷新头像 |
| `HomePage::sig_quit_login` | `MainWindow` → 切回登录页 |
| `Navigation::routeChanged(routers)` | `HomePage::slot_route_changed`（**页面切换唯一入口**） |
| `BreadcrumbBar::activated(int)` | `HomePage::onCrumbActivated` |
| `ClickLabel::enter` / `clicked()` | `HomePage`（弹个人菜单）/ `LoginPage`、`PersonallnfoPage` |
| `ButtonDelegate::clicked(index, idx)` | `UserMgrPage`、`MenuMgrPage`、`DeptMgrPage`（0/1/2 = 新增/修改/删除；部门页 0 是「新增下级」） |
| `PagingDevice::pageChanged(int)` | `UserMgrPage::loadPage` |
| `MsgBox::Ok_clicked()` | 单条/批量删除确认回调 + `ContextHolder::confirmSuperAdminWrite(Async)` 的超管写操作确认；`ContextHolder::requireSuperAdmin` 的权限提示框**刻意不接** |
| `AsyncDb::run` / `AsyncDb::query<T>` → `QMetaObject::invokeMethod(context, ..., Qt::QueuedConnection)` | 后台读库/写库结果回 GUI 线程：`done` 里填 model / 弹通知 / `emit sig_saved()`；context 析构时未投递回调自动丢弃 |
| `UserAddDlg::sig_saved()` | `UserMgrPage::on_Renovate_clicked`（新增/修改共用，首次创建弹窗时连一次） |
| `RoleAddDlg::sig_saved()` | `RoleMgrPage::on_Renovate_clicked`（同上） |
| `MenuAddDlg::sig_saved()` | `MenuMgrPage::on_Renovate_clicked`（新增/新增子菜单/修改三条入口共用） |
| `DeptAddDlg::sig_saved()` | `DeptMgrPage::on_Renovate_clicked`（新增下级/修改共用） |
| `PayDlg::finished()` | `Replenishing::clearSelection` |
| `AvatarChoose::sig_avatar_affirm(QPixmap&)` | `PersonallnfoPage` → `AsyncDb::run` → `UserService::modify_avatar`（后台写库，成功后 GUI 线程 setAvatar） |
| `AvatarChooseBox::pixmapChanged(QPixmap)` | `AvatarChoose` 预览 |
| `PersonallnfoPage::sig_avatar_update(QPixmap)` | `HomePage` 更新右上角头像 |
| `NotifyTipBox::disappeared(self)` | `NotifyTipManager` → `removeOne + deleteLater` |
| `NotifyTipManager::newNotifyTip` | 自连 `slot_newNotifyTip` |
| `Navigation::navigationChanged`、`HoverButton::enter/leave` | **当前无接收方** |

各页面的 `on_XXX_clicked()` 槽没有显式 `connect`，靠 `setupUi()` 里的 `QMetaObject::connectSlotsByName` 按命名自动关联。

### 6.4 所有权与生命周期（最容易出事的一块）

| 对象 | 谁拥有 | 代码里的容器 | 规则 |
| --- | --- | --- | --- |
| `HomePage`（登录后才有） | `std::unique_ptr` 独占，同时 `addWidget` 进 `ui->HomePageContainer` 布局由 Qt 托管显示 | `MainWindow::m_homePage` | 每次登录 `reset()` 再 `make_unique`，保证路由按新账号加载；`MainWindow` 析构时先 `reset()` 再 `delete ui`；销毁后把 `NotifyTipManager` 视口重设回 `MainWindow`，避免悬空裸指针 |
| `QStackedWidget` 里的路由页（`Replenishing` / `UserMgrPage` / `MenuMgrPage` / `RoleMgrPage` / `DeptMgrPage` / 占位页） | Qt 父对象树（`addWidget` 接管） | `QMap<QString, QPointer<QWidget>> m_pages` | `QPointer` 只是**弱引用观察**，绝不能用 `unique_ptr`/`shared_ptr`，否则双重释放 |
| 头像菜单弹出的独立窗口（`PersonallnfoPage` / `HelpCenter`） | 标准 C++ 智能指针 | `std::unique_ptr<QWidget> m_personalPage` | 单槽位模板 `showPersonalPage<T>()`：同类复用、异类 `reset()` 销毁旧窗口；**不能设 `WA_DeleteOnClose`**（Qt delete 与 `unique_ptr` 各删一次 → 堆破坏），`close()` 只隐藏 |
| 复用弹窗（`MsgBox`、`UserAddDlg`、`MenuAddDlg`、`RoleAddDlg`、`DeptAddDlg`、`PayDlg`、`AvatarChoose`） | `Coating::popup()` 挂成 Coating 子对象 | `QPointer` 观察 | Hide 时被摘 parent，所属页面析构里手动 `delete m_xxxDlg.data()`，**删之前必须先 `Coating::instance()->dismiss(x)`**（见下条）；复用 `MsgBox` 时每次 `popup` 前先 `disconnect(box, nullptr, this, nullptr)` |
| 页内临时浮层（生日日历、手机号面板、头像选择框） | 无 parent（`Qt::Popup` 必须独立成窗），自己管 | `QPointer<QCalendarWidget>` / `QPointer<QWidget>` / `QPointer<AvatarChoose>` | `Qt::Popup` 点外面只是 hide、不 close，**不是"点了外面就自动释放"**：统一在"下次创建前"和"页面析构时"显式 `deleteLater`，否则每点一次漏一个顶层窗口 |
| `Ui::XxxClass* ui`（19 个界面类） | 标准 C++ 智能指针 | `std::unique_ptr<Ui::XxxClass>` | 用 `std::make_unique` 初始化，**不再有 `delete ui`**；uic 只生成纯数据类，没有 QObject 父，交给 `unique_ptr` 是唯一正确答案 |
| `Coating` / `NotifyTipManager` / 各 Service / Dao / `ContextHolder` | `Singleton<T>` 静态裸指针，进程退出才回收 | — | `Coating::setViewPort()` 用 `QObject::destroyed` 信号在父对象删 children **之前** `setParent(nullptr)` 摘钩，避免单例变野指针；`QEvent::Destroy` 不经过 `eventFilter`，不能用它。`instance()` 靠 C++11 函数内静态变量保证线程安全，**不要再套 `std::once_flag`**；故意不释放（Qt 静态析构顺序不可靠，交给 OS 回收） |
| `QMenu* m_personalMenu`、`m_model(this)`、`m_pager(ui->pager)` | Qt 父子对象树 | 裸指针（非拥有） | 有 parent 就不上智能指针 |

**使用 `Coating::popup()` 的页面**都要在 `showEvent()` 里 `Coating::instance()->setViewPort(this)`：Coating 是全局单例，被别的页面挂走后切回来，弹窗会跑到别的页面上。`UserMgrPage`、`MenuMgrPage`、`RoleMgrPage`、`DeptMgrPage`、`Replenishing`、`PersonallnfoPage` 均已补。

### 6.5 单例清单

继承 `Singleton<T>` 的 14 个类：`ContextHolder`、`UserDao`、`MenuDao`、`DeptDao`、`RoleDao`、`RoleMenuDao`、`RoleUserDao`、`UserService`、`MenuService`、`DeptService`、`RoleService`、`Coating`、`NotifyTipManager`、`RedisCache`。
`Config::instance()` 是另一套实现（返回新的 `unique_ptr`，每次新建）；`UserService` 用 `shared_ptr<UserDao>` 接管单例裸指针，因两者同为单例、进程内不析构，目前不会触发 delete，但属于口径不一致的隐患。

---

## 7. 关键约定

- **include 顺序**：自定义头文件 `"xxx.h"`（含 `ui_xxx.h`）写在库头文件 `<QWidget>` 之前，全项目统一。
- **实体前置声明**：`User` / `Menu` / `RouterVo` / `MetaVo` 都是 `struct`，前置声明必须写 `struct`。
- **UI 结构**：每个 `.ui` 根 widget 下必须先垫一层 plain `QWidget`（如 `bg` / `Function_zone`）承载白底圆角样式，内容控件放进它的布局，不允许直接拼在顶层布局上（顶层是自定义 QWidget 子类，样式表背景默认不生效）。
- **弹窗主/次按钮**：所有弹窗的确认按钮 `objectName` 固定为 `define`、取消按钮固定为 `remove`，这条**跨界面复用**的样式只写 `Resources/qss/style.css` 一份（主按钮 `rgb(0,170,255)` 白字 → 悬停 `rgb(0,85,255)`；次按钮悬停 `rgb(200,200,200)`）。新弹窗沿用这两个名字即自动生效。
- **只有 `define` / `remove` 允许悬停变色**。除此之外的按钮——工具栏图标按钮、上传弹窗的「本地文件」、窗口最小化/关闭、队列删除——**不要**加 `:hover` 变色，需要按下反馈就写 `:pressed`。之前 `#bg QPushButton:hover` 这类「整片按钮」通配规则已经全部摘掉，别再写回来。
- **样式分层**：`style.css` **只放全局样式**（`QTreeView` / `QToolTip` / `QMessageBox` / `#define` / `#remove` / 勾选框指示器）；凡是只有某一个界面用的样式——充值金额按钮、上传弹窗整块——**一律写回该界面的 `.ui` 顶层 `styleSheet`**，不往全局表里塞。
- **改完 `.ui` 要全量重生成**：uic 重新产出 `ui_*.h` 后 ninja 常回 `no work to do`，obj 里还是旧 QSS，界面看不到改动。可靠做法是删掉 `HdyStudentManager_autogen` 与全部 `*.obj` 后再 build（全量 57 步），并核对 `.ui` 数 == `ui_*.h` 数、每个 obj 时间 ≥ 对应 ui 头。
- **权限**：所有「当前登录用户」判定收口到 `ContextHolder` 静态 API，`"超级管理员"` / `"教职员工"` / `admin` / `common` / `teacher` 字面量只在 `ContextHolder.cpp` 出现一次；`getSelf()` 只用于读写具体字段。三档角色：`common` 普通用户、`admin` 超级管理员（读写全量）、`teacher` 教职员工（**可读全部菜单但无任何写权限**，靠 `role.role_key` 标识，不需要在 `Function_menu.perms` 里加 teacher）。导航级过滤在 `MenuDao::GetMenuListByUserId()`：`menu == nullptr` 返回该用户可见的完整平铺列表，非 nullptr 只取其直接子菜单；`userId` 支持数字 id 或账号。普通用户按 `Function_menu.perms` 直接放行全部非 admin 菜单，**不再依赖 `role_menu` 逐项命中**；`perms=admin` 的菜单及其整棵子树（角色管理 52 / 系统管理 53 / 日志管理 54 + 登录日志 251 / 操作日志 252）仅 admin / teacher 可见。`role_user` 用于识别绑定了 admin / teacher 角色的用户。角色新增/修改弹窗的可读列表是 `QTreeView` 菜单树，**列出全部菜单**，勾选项表示当前角色能否查看该菜单，勾选范围统一取 `GetAssignableMenuList(roleKey)`（admin / teacher 全勾，common 只勾 10 项非 admin）；不可查看的项灰色且不可勾选。权限标识与菜单权限字符都改成 `QComboBox`（`Common/Widgets/PermissionCombo.hpp`，data 才是写库值），角色下拉切换会立刻重算整棵树的勾选，旁边 `help.svg` 问号图标悬停提示「common可以读取部分菜单，teacher可以读取所有菜单，admin拥有所有权限」。保存时事务覆盖写 `role_menu`，Service 层按 perms 二次校验。线上 `role_menu` 现有：common 角色 10 项、admin 角色 15 项；teacher 角色由超管在角色管理里新增，勾选全部 15 项后随 `role` 一起在一个事务里落库。**用户新增/修改弹窗的角色下拉就是这三档**（普通用户 / 超级管理员 / 教职员工，对应 `role.role_id` 1/2/3），选中值以角色名写进 `user.remark` 并以角色名回查 `role` 表拿 `role_id` 写 `role_user` —— 两个字段是同一份权限数据的两种表示，必须成对更新（详见「⑤ 管理端新增用户链路」下的说明）。
- **超管写操作必须过身份验证**（`Common/Widgets/Authentication/`）：超级管理员的任何数据库写操作，在真正写之前必须先输一次登录密码。口径是**一次登录验一次**——第一次写弹框，通过后本次登录内不再问；`ContextHolder::setSelf()` / `clearSelf()` 都会调 `Authentication::resetSession()` 清零，状态只在内存，不落盘、不进 Redis，重启或换账号都要重验。
    - 两个入口：走 `ContextHolder::confirmSuperAdminWrite(Async)` 的（新增/修改用户·菜单·部门·角色、删除角色、分配角色）内部已经接好「先验身 → 再弹警告框」；页面自己弹了 `MsgBox`、在 `Ok_clicked` 里直接 `AsyncDb::run` 的（单条 / 批量删除用户·菜单·部门），把 `AsyncDb::run` 换成 `Authentication::runVerifiedWrite(action, this, job, done)` 即可，参数顺序完全一致。
    - 密码比对**不查数据库**：先比内存里的 `ContextHolder::getSelf()->password`（与登录页同口径的明文，正常情况永远准 —— 改密码只发生在登录页，那时没有 `getSelf()`）；内存对不上再查 `UserService::UserList()` 的用户列表缓存（`RedisCache` 命中直接反序列化，miss 才回源一次并回填，缓存里带 `password` 字段），命中后顺手纠正内存。不用 `UserService::searchUser_name` —— 它带「账号必须 12 位」的登录页约束，拿来做校验会把历史账号判错。
    - 取消（取消按钮 / 右上角 × / Esc）什么都不执行，回调不会跑；页面在等待期间被销毁（`QPointer` 观测到 context 已空）同样不回调。
    - **明确不接这道闸门**：个人中心的头像 / 昵称 / 性别 / 生日 / 手机号（改的是自己的资料，全部走 `AsyncDb::run` 直写），以及注销账号（本来就要输密码）。改个昵称还要再输一遍登录密码属于体验倒退；`PersonallnfoPage` 的类注释里也写死了这条，别顺手替换成 `runVerifiedWrite`。
- **新增查重只读内存**：角色页从 `RoleMgrPage::m_pageCache`（翻过的页 + 当前表格行）收 `角色名称 / 权限标识` 集合，菜单页额外保存一份全量菜单树 `MenuMgrPage::m_allMenus`（树形展示无分页器），递归收 `菜单名称` 集合；两个集合分别通过 `RoleAddDlg::setExistingKeys()` / `MenuAddDlg::setExistingNames()` 传给弹窗，在**字段校验后、警告确认前**拦截重复，不为此查数据库。修改态不查重（排除自己）。Service 层原有的唯一性校验保留作绕过界面时的兜底。
- **搜索/过滤优先走内存**：凡是内存里已有全量数据的（菜单页 `m_allMenus`、角色分配弹窗的源 `m_model`、各页 `m_pageCache`），搜索框 / 筛选下拉 / 查重一律纯内存过滤，不发 query。`MenuMgrPage` 只在进入页面与增删改成功后用 `reloadAllMenus()` 查库刷新全量树；搜索回车和下拉切换调 `on_searchBtn_clicked()` 做内存过滤，复刻 `MenuService::SearchMenu` 的「命中项 + 补祖先」语义（用 `Menu` 浅拷贝承载过滤后的 children，不污染 `m_allMenus`）。`AssignRole` 用 `QSortFilterProxyModel` 过滤视图，隐藏行的勾选状态仍在源 model，差异提交不受影响。
- **删除用户 = 伪删除**：`UserDao::delete_user_by_id()` 是 `UPDATE ... SET user_state = 0`，整行保留；注销 `unsubscribe_user(id, password, con)` 用一条
  `UPDATE ... SET user_state = 0 WHERE id = ? AND password = ? AND user_state <> 0`
  靠 `numRowsAffected() > 0` 原子完成验密 + 停用；`UserService::unsubscribe_self()` 的 id 强制取 `selfId()`，UI 只传密码。**密码按项目现状明文存库，不要擅自引入哈希**。
- **用户名敏感词**：`Common/Base/SensitiveWords.hpp` 是内存词库（header-only，函数内静态容器，全 TU 共享一份），检测时先去掉空白/常见分隔符并转小写，挡住「毛 泽-东」「傻 逼」这类拆分绕过。内置表按四组分：中国近现代领导人/历史人物、新中国当代领导人、其他知名国家领导人（以上三组共 43 词），以及**侮辱性辱骂词汇 / 歧视性称谓 / 历史伤痛类称谓**（`傻逼`、`你他妈`、`操你妈`、`狗日的`、`贱人`、`东亚病夫`、`支那`、`小日本`、`黑鬼`、`娘炮`、`慰安妇` 等）。词库可运行时 `add/remove/reset`，进程退出即恢复内置表。
- **敏感词是「所有文本字段」的硬闸门**（`Common/Utils/SensitiveGuard.hpp`）：任何新增/修改弹窗在点确定时，把要落库的文本字段一起交给 `SensitiveGuard::hit({ {字段名, 文本}, ... }, this, true)`；命中就弹 `MsgBox::Warning` 警告框（正文形如「「部门名称」包含敏感词：傻逼，请修改后再提交。」）并**直接 return，什么都不写**。已接入：用户（昵称；账号是系统生成的数字，不查）、菜单（菜单名称 / 路由名称 / 路由地址 / 组件路径）、部门（部门名称 / 负责人 / 备注）、角色（角色名称 / 备注）、个人中心昵称、登录页注册用户名。`MsgBox` 新增 `Closed()` 信号，警告框关掉后把正在编辑的弹窗重新挂回 `Coating` 遮罩，用户改完词可以接着提交，不用重开重填。
    - 唯一例外是**密码**：密文输入、不参与任何展示，限制密码用词只会让用户没法设置自己想要的强密码。手机号有 `^1[3-9]\d{9}$` 的数字正则，天然不含词。
    - 业务层兜底：`UserService` / `MenuService` / `RoleService` / `DeptService` 的写入口各再判一次（`MenuService` / `RoleService` / `DeptService` 抛 `std::runtime_error`，`AsyncDb` 会把异常文本直接当失败原因显示出来），绕过界面也写不进去。
- **角色表名**：`role` 是 MySQL 8 关键字，所有 SQL 写成 `` `role` ``（带反引号）。`SqlBuilder::validIdentifier()` 只允许 `[A-Za-z0-9_]`，会拒绝带反引号的表名，所以 `RoleDao` 手写成参数化 SQL：表/列名写死在代码里，值一律走 `?` 占位符。表名集中在 `Dao/RoleDao.h` 的 `kRoleTableName`，换库表名只改这一处。
- **新增角色 = 两表一事务**：勾选的菜单 ID 先填进 `Role::menu_ids`（非数据库字段），`RoleService::insertRole()` 按 `role_key` + `perms` 过滤后交给 `RoleMenuDao::insertRoleWithMenus()`，后者在同一个 `QSqlDatabase` 事务内先 `RoleDao::insert_role()` 回填自增 id，再批量 `INSERT role_menu (role_id, menu_id)`；任一步失败 `rollback()`。修改态的授权覆盖写走 `RoleMenuDao::replacePairs()`，同样自带事务。Dao 方法都接受显式 `con`，整条链路不能中途重新 `getConnection()`，否则事务会断在不同连接上。
- **系统角色保护**：`超级管理员 / admin` 与 `教职员工 / teacher` 不允许删除、停用，也不允许改名称与权限标识，否则用户表 `remark` 或 `role_user` 会失去对应角色、整套权限判定悬空。teacher 角色由超管在角色管理里新增，新增后即受同样保护。保护在 `RoleService` 业务层，UI 只是把控件置灰。分配角色时也禁止取消当前登录超管自己的 admin，避免把所有超管踢出去后系统无人可管。
- **部门三级 ID 规则**：`dept` 表一级固定 ID `1`（总公司）、二级 `[2,50]`（分公司）、三级 `[51, UINT32_MAX]`（大型部门）；三级以下由分公司自行管理，不入库。`DeptService::idSegmentForParent()` 收口段位，`DeptDao::insertDeptWithId()` 在同一事务里找空洞并插入。删除是伪删除，但**只允许删叶子节点**：`deleteDept` / `deleteDepts` 先整批校验，任一所选节点还有下级就整批拒绝（超管也不例外），不做级联删子树——级联是个不可撤销的大动作，一旦点错整棵树就没了。伪删除行仍占主键，ID **不复用**。修改态锁住上级下拉，避免级联重写 `ancestors`。
- **显示顺序（`order_num`）自动推导**：新增时不允许外部指定，`DeptService::insertDept()` 按「同级（同 `parent_id`）已有最大 `order_num` + 1」算出来，同级没有部门则从 1 开始；总公司固定 1。`DeptDao::MaxOrderNum()` **不过滤 `is_deleted`**，所以删掉中间某个部门后新增仍排末尾，不会去补它腾出来的号——和主键不复用是同一套口径。新增弹窗里的「显示顺序」框是**只读预览**：`DeptMgrPage` 首屏那次 `GetDeptTreeWithOrders()` 已经把每个父节点的最大序号一起取回（`m_maxOrderNums`），切换上级时本地查表算出「这条会排第几」，不额外发 query；真正落库的值仍由 Service 再算一次（界面传来的值一律被覆盖）。修改态保留可编辑，管理员可以手工调整既有部门的顺序。
- **部门邮箱必须是 `@91.com`**：`Common/Utils/EmailValidator.hpp`（header-only）是唯一规则来源——`isValid()` 空值放行（邮箱选填）、非空必须是 `name@91.com`（域名大小写不敏感、本地部分禁首尾点与连续点），`normalized()` 落库前去空白并把域名转小写，`errorText()` 是界面提示文案。`DeptAddDlg` 在输入出现 `@` 之后实时校验（只打本地部分时不亮红字，免得第一个字符就红一片）、失焦补判一次、点确定再拦一次；不合规时在输入框**正下方**的 `emailError` 上挂红字（`rgb(255,0,0)`）。`DeptService::insertDept / updateDept` 各再判一次兜底，绕过界面也写不进别的域名。弹窗这一行用 `QGridLayout` 排版（提示占第 1 行），错误行恒定占 16px 高度，所以红字出现/消失时同排的「备注」不会上下跳。新增其它邮箱输入框直接 include 这个头文件即可，不要另写正则。
- **文件上传 = `UploadFiles` 弹窗 + `FileTransfer` 任务**：入口在用户管理页工具栏的 `upload_files` 按钮（`UserMgrPage::on_upload_files_clicked`），弹窗照常交给 `Coating::popup()`，因此析构时同样要先 `dismiss` 再 `delete`。选中即开始，没有「开始上传」按钮。
    - 传输目标是 `FileTransfer::uploadDir()`，即 `Config::profilePath()/uploads`；`profilePath` 为空时退到 `QStandardPaths::AppDataLocation`。**当前是本地落盘，不是网络上传**——项目只挂了 Qt Core/Gui/Sql/Widgets，没有 Qt Network。接真实服务端时只改 `FileTransfer::run()` 里那段读写循环，`progressed` / `finished` 信号、`cancel()` 语义、线程池生命周期都不用动，`UploadFiles` 完全不感知。
    - `FileTransfer` 是 `QObject + QRunnable`，走 `QThreadPool::start(new FileTransfer(...))`，属于「允许裸 new」的两处例外之一（`setAutoDelete(true)`，交给线程池删）。**它不能有 parent**，否则线程池和 Qt 各删一次。调用方手里的指针只用来 `cancel()`，`finished` 回来之后必须立刻置空。
    - 分块 64KB、进度每 256KB 或收尾报一次（太密会刷爆事件队列）；取消后**删掉写了一半的目标文件**，不能让用户以为传成功了；同名文件自动加 ` (1)` ` (2)` 后缀，重名判定加 `QMutex` 串行，否则并发任务会算出同一个目标名。
    - 单文件上限 500MB、单次 100 个、目录递归深度 8（防止把盘符根目录拖进来扫全盘），跳过的数量会在通知里说清楚，不做静默丢弃。
    - 标题栏的「最小化」在遮罩弹窗里做不了真正的收起，实现为「解除遮罩绑定 + hide」：上传继续跑，回到入口再点开会原样回来；「关闭」= 取消全部未完成任务。
- **`.ui` 里的 `<spacer>` 默认是 Expanding**：只想做固定间距时必须显式写 `<property name="sizeType"><enum>QSizePolicy::Policy::Fixed</enum></property>`，否则它会和真正的弹性 spacer 一起瓜分剩余空间，界面看起来「内容整体往下坠」。即使两端都写成 Expanding，`QBoxLayout` 也不保证 1:1 平分，需要居中时在 cpp 里补 `setStretch(0, 1)` / `setStretch(count()-1, 1)`。
- **图标一律来自 iconfont 导出并进 `Resource.qrc`**：`notice.svg`（提示条喇叭）、`file_doc.svg` / `file_image.svg` / `file_zip.svg`（上传队列按后缀分三档）。不再用 `QFileIconProvider` 的系统图标——Windows 上是彩色拟物风，和项目其它线条图标放一起很突兀。新增图标记得同时跑 `out/_rescheck/check_resources.py`，qrc / 源码引用 / 磁盘三方必须一致。
- **测试 DAO**：显式传 `QSQLITE :memory:` 连接，默认实参 `getConnection()` 不会被求值，不会连远程 MySQL。`DeptService` 的所有方法同样接受显式 `con`。SQLite 也认反引号，角色 DAO 的 SQL 可以直接在内存库里跑通。
- **改 `.h` 会触发全量重编**（`OBJECT_DEPENDS`），尽量别往窗口类头文件里加私有成员；能从 `ui` 取的指针就别存成员。
- **内存所有权三条硬边界**（改代码前先对号入座）：
  1. **有 Qt parent 的，一律裸指针**。`new QLabel(this)`、`new QStandardItemModel(this)`、`setItemDelegate(new XxxDelegate(view))`、`layout->addWidget(new QWidget)`、`setView(new QTreeView)` 都是父对象接管，改成 `unique_ptr` 就是双重释放。
  2. **没有 parent 又需要跨函数存活的，用 `QPointer` 观察 + 显式释放**。观察指针（视口、当前弹窗、跨页面缓存）必须是 `QPointer`，因为对方随时可能先死；拥有关系由"创建它的那段代码"在析构时负责。
  3. **纯 C++ 对象与 `Ui::XxxClass`，一律 `make_unique` / `make_shared`**，不留裸 `new`/`delete`。
  - 例外只有两处，且都在注释里写明了原因：`QThreadPool::start(new DbXxxTask(...))`（线程池 `setAutoDelete(true)` 接管，`unique_ptr` 会在 `start()` 返回时立刻析构 → UAF）、`Singleton<T>::instance()`（静态析构顺序不可靠，交给 OS）。
- **`Coating::popup()` 的弹窗不能直接 `delete`**：`popup()` 会把弹窗 `setParent(this)` 并记进内部列表，直接删会让遮罩在视口 resize 时解引用野指针。释放前先 `Coating::instance()->dismiss(x)`，它一次性断开事件过滤器、parent、内部记录三条线索。
- **遮罩必须盖住整窗，不是只盖内容页**：`popup()` 把遮罩挂到 `m_viewPort->window()`（主窗口）并铺满整窗。挂在页面上的话，左侧导航栏和顶栏露在遮罩外面，用户点一下就能切页，新页面 `showEvent` 里的 `setViewPort()` 会把遮罩连弹窗一起隐藏 —— 模态等于没有。
- **遮罩的模态边界**：鼠标由遮罩物理遮挡；键盘焦点靠显示期间挂在 `qApp` 上的事件过滤器拦截（Tab/Shift+Tab 是窗口级焦点链，会从弹窗跳到被盖住的控件上，拦不住就等于没锁）。拦不住的两类不走 widget 事件链：系统标题栏拖动、应用级 `QShortcut`。
- **弹窗可以叠放**：`popup()` 会把新弹窗追加进列表并 `raise`，旧弹窗保持可见；上层 `hide()` 时回退到列表里**还可见**的下层弹窗，全都没有才收起遮罩。所以「新增用户里点保存 → 弹身份验证 → 验证通过 → 弹警告确认 → 关掉新增弹窗」这条链能正常收尾，不会出现遮罩卡住或下层弹窗被意外摘掉。

---

## 8. 已知遗留与未完成

**功能未接线 / 空壳**

- 原四套独立编辑弹窗（`UserUpdataDlg` / `MenuUpdataDlg` / `RoleEditDlg` / `RoleUpdateDlg`）已于 2026-11-25 删除，三个管理模块的新增与修改各共用一个 `*AddDlg`（靠 `setXxx()` 切态）。
- 菜单修改态的上级菜单下拉被禁用，沿用原 `parent_id`；如需改父菜单，只能删除后重建。
- `UserService::unsubscribe_self()` 底层已就绪，**尚无 UI 调用点**。
- `Home` 的搜索框、`HelpCenter` 的按钮均无业务逻辑；`HomePage::setCurrentPage()` 无调用者。
- `PostMgrPage`（岗位管理，菜单 59）仍是空目录占位，尚未实现。
- 充值 / 支付是本地模拟流程，没有接真实支付。

**编译进工程但未使用**：`NavTreeDelegate`（未 `setItemDelegate`，且引用了 qrc 中不存在的 `:/Resource/icons/arrow-*.svg`）、`HoverButton`、`Defer`、`Navigation::navigationChanged`、`MenuService::is_Perm`、`FloatingLayout`（`.h/.cpp` **未加入 CMakeLists.txt**）。

**目录与 Git 状态**：`Module/Home/FunctionMenu/` 那份放错位置的整份副本**已从工作区删除**（Git 里显示 27 个 `D`）；它此前保留了 2026-11-10 权限改动后的原版代码，曾用于逐字恢复被误还原的三个 cpp，删前已确认正本恢复完成。新增的 `Module/FunctionMenu/Manage/RoleMgrPage/AddRole/`、`Module/FunctionMenu/Manage/UserMgrPage/AddUser/` 是未跟踪目录，提交前记得 `git add`。

**角色管理待确认项**：`D:/Desktop/role.sql` 只有两条 `INSERT`（`普通用户/common/1`、`超级管理员/admin/2`），没有 `CREATE TABLE`；建表语句按 `Role.hpp` 的列注释推定后写在 `Dao/RoleDao.h` 的注释里，列名已和 INSERT 核对一致。还需确认 `Function_menu` 表里「角色管理」菜单的 `path` 与 `is_active=1`，否则导航里看不到入口（`HomePage::pageForRoute` 已对含 `role` 的路径做兜底）。

**口径 / 一致性问题**

- `LoginPage` 未检查 `user_state`，伪删除或已注销的账号仍可能登录；用户列表也未过滤 `user_state = 0`。
- `MenuDao::DeleteMenu()` 仍是真 `DELETE`，与用户的伪删除策略不一致；`is_unsubscribe` 字段只读不写。
- `MenuService::GetMenuTree()` 走 `Dao::GetMenuList()`（不过滤 `is_active`），`GetRouters()` 走 `Dao::GetMenuTree()`（只取 `is_active=1`），两者口径不同。
- `Config::instance()` 不是进程级单例；`UserService` 用 `shared_ptr` 接管单例裸指针。
- `RouterVo::rdeirct` 拼写错误；`Menu.hpp` 缺 `#include <memory>`，靠传递包含才编译过。
- 退出登录未清空 `ContextHolder::m_user`。
- `getSelf()` 返回非 `const shared_ptr<User>`，内存态 `remark` 可被改写。
- `Dao/SqlConnection.hpp` 硬编码数据库地址与明文账号口令；上线前必须外置为配置。
- `LoginPage::on_LoginBtn1_clicked()` 里 `user->user_state` 的判断在 `!user` 判空之前，存在空指针解引用风险。

---

_维护提示：新增业务页面时，改动集中在 `Module/` 下新增界面类、`HomePage::pageForRoute()` 加一条 `case`、`CMakeLists.txt` 的 `PROJECT_SOURCES` 登记三个文件，然后重新 configure（新增了 `.h`）。_
