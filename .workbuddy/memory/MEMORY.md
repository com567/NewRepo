# HdyStudentManager 项目约定

## 代码风格
- include 顺序：自定义 `"xxx.h"`（含 `ui_xxx.h`）必须在库头 `<...>` 之前。
- `User`/`Menu`/`RouterVo`/`MetaVo`/`Role` 都是 `struct`；前置声明必须写 `struct`，写 `class` 会因 MSVC 装饰名 V/U 不同导致 LNK2019。

## UI 准则（牢大定）
- 每个 `.ui` 顶层 widget 下先垫一层 plain QWidget（`bg`/`Function_zone`）承载白底圆角样式，内容控件放进它的布局；不允许直接拼在顶层布局。顶层是自定义 QWidget 子类，样式表背景默认不生效，plain 子 QWidget 才生效。样板：`MenuAddDlg.ui`/`PersonallnfoPage.ui`/`UserUpdataDlg.ui`。

## 构建
- `vcvars64.bat` 依赖 `reg.exe` 被拦。手工设 MSVC `INCLUDE`/`LIB`/`PATH` 后跑 Ninja：`D:\Program Files\Microsoft Visual Studio\2022\Enterprise\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe -C D:\_Q2026\HdyStudentManager\out\build\debug HdyStudentManager`。`INCLUDE` = MSVC include + SDK ucrt/um/shared/winrt；`LIB` = MSVC lib\x64 + SDK ucrt\x64/um\x64；`PATH` 加 MSVC bin\Hostx64\x64、Qt bin、SDK bin。
- 版本：MSVC 14.44.35207、Qt 6.11.1 msvc2022_64、cmake `D:\CMake\bin`。**SDK 在 `D:\Windows Kits\10`**（不是 C 盘）；指错会让所有 TU 报 `C1083 找不到 stddef.h`。
- 中文 `cl.exe` 的 `/showIncludes` 是 GBK、`rules.ninja` 前缀是 UTF-8 → Ninja 采不到依赖（`#deps 0`）→ 改 `.h` 不重编 → 两个 TU `sizeof` 不一致 → `new T` 按旧大小分配导致堆越界（`HEAP CORRUPTION DETECTED`）。已在 `CMakeLists.txt` 用 `file(GLOB_RECURSE)` 收全部 `.h/.hpp`（排除 out/、.workbuddy/）+ `OBJECT_DEPENDS` 兜住。
- **新增 `.h` 后必须重新 configure**：GLOB 只在 configure 时求值，新头文件不进依赖边，改它不会触发重编（2026-11-25 `SensitiveWords.hpp` 实测）。改 CMakeLists.txt 自动触发，也可 touch 它。复核用 `改 .h + ninja -n`，别信 `-t deps`。
- 日志过滤 `error|FAILED|\[\d+/\d+\]|ninja:` 就够。cmd 脚本必须纯 ASCII（GBK 读脚本，中文注释会串行丢变量）。尽量别往窗口类 `.h` 加私有成员（会改所有 include 它的 TU 的类布局）。

## 对象所有权
- **启动时序**：`HomePage` 不在 `MainWindow.ui` 里做提升控件，登录前根本不存在；`MainWindow::enterHomePage()` 收到 `LoginPage::sig_login_finished`（此时 `ContextHolder::setSelf` 已完成）后才 `make_unique<HomePage>` 并 `addWidget` 进 `HomePageContainer`，每次登录都重建，路由在 HomePage 构造的 `initNavigation()` 里按当前账号加载，换账号不残留旧菜单。退出只切回登录页，下次登录再建。`HomePage.cpp` 必须显式 `#include "HomePage.h"`——以前靠 uic 生成的 `ui_MainWindow.h` 提升控件 include 间接拿到类定义，去掉提升后立刻 C2027。HomePage 构造会 `NotifyTipManager::setViewPort(this)` 抢走全局视口，MainWindow 建完主页后必须改回 `setViewPort(this)`，析构时也重设，避免悬空裸指针。
- `Coating` 单例 `setViewPort()` 用 `setParent(view)` 挂进 Qt 树，退出时被 parent delete 成野指针。已在 `setViewPort()` 里 `connect(view, &QObject::destroyed, ...)` 提前 `setParent(nullptr)`，并用 `m_viewPort != view` 守卫。`QEvent::Destroy` 不走 eventFilter，无效。
- **Qt 对象树托管的控件**（有 parent / `addWidget` 进 QStackedWidget）→ 只能用 `QPointer` 弱引用，绝不能 `unique_ptr`/`shared_ptr`（double free）。例 `HomePage::m_pages`。
- **无 parent 的顶层窗口** → `std::unique_ptr<QWidget>` 独占。例 `HomePage::m_personalPage`。`QPointer` 不是智能指针，不拥有所有权。
- **绝不要同时用 `WA_DeleteOnClose` 和 `unique_ptr`**：各删一次必堆破坏。用 `unique_ptr` 时 `close()` 只隐藏，下次复用 `show()`。
- `HomePage::showPersonalPage<T>(onCreated = {})` 模板定义放 `.h` 末尾：`dynamic_cast<T*>` 同类复用、异类 `reset()` 再 `make_unique<T>()`；`onCreated` 仅首次创建调用。新增板块 = 菜单里一行 `showPersonalPage<XxxPage>()`，不加成员变量。
- `Coating::popup()` 的弹窗 Hide 时被摘 parent，Qt 树不再管 → 页面析构里手动 `delete m_xxxDlg.data()`。别设 `WA_DeleteOnClose`。

## 权限与弹窗
- 身份判断全收口 `ContextHolder` 静态 API：`superAdminRole()`/`isSuperAdminRole(remark)`（`"超级管理员"` 字面量唯一来源）、`superAdminRoleKey()`/`isSuperAdminRoleKey()`（`"admin"`）、`normalRoleKey()`（`"common"`）、`isLoggedIn()`/`isSuperAdmin()`/`isSelf(id)`/`selfId()`（未登录 -1）、`requireSuperAdmin(action)`（UI 闸门，函数内 static QPointer<MsgBox> 复用，不接 Ok_clicked）。`getSelf()` 只在读/改具体字段时用。
- **导航菜单按角色过滤**：线上库除 `Taoist_temple_user`/`Function_menu` 外还有 `role_user`/`role_menu`。`MenuDao::GetMenuListByUserId(menu, userId, con)`：`userId` 收数字 id 或账号；超管（remark 或 role_key=admin）全量 is_active=1；**普通用户按 `Function_menu.perms` 直接放行所有非 admin 菜单，不查 role_menu 白名单**（白名单只配少数会漏菜单，2026-11-26 实测漏 10 项）；`role_user` 只用于识别绑定 admin 角色的用户。`perms=admin` 的菜单及整棵子树（角色管理 52 / 系统管理 53 / 日志管理 54 + 登录日志 251 / 操作日志 252）非 admin 角色不可见；代码里保留「admin 父节点下的 common 子节点提升为一级」的通用兜底（当前数据不触发）。`menu != nullptr` 只取其直接子菜单。`MenuService::GetRouters()` 已登录走过滤、未登录走全量；另留 `GetRoutersByUserId()`。线上 role_menu 已按此口径补全：role_id=1 共 10 项 common，role_id=2 共 15 项。
- **角色可读列表（TreeView 菜单树）**：`RoleAddDlg` 的 `menuTreeView` 是 `QTreeView` + `QStandardItemModel`，按 parent_id 拼树、隐藏表头、expandAll；节点「勾选框 + 菜单名」，menu_id 放 `Qt::UserRole`，`checkedMenuIds()` 必须递归整棵树。**显示全部菜单（含 admin 菜单）**——数据来自 `MenuService::GetAllMenus()`（平铺 is_active=1）；勾选状态直接由当前 `role_key` + perms 判定：admin 角色全勾，其它角色只勾 `perms != admin`，不可查看项 `Qt::Unchecked` 且去掉 `Qt::ItemIsEnabled` 不可勾选。`onKeyChanged()` 整棵树按新标识重算勾选；`setRole()` 不再读 `role_menu` 回填（可见性已按 perms 判定）。保存时 `RoleService::setRoleMenus()` → `RoleDao::setMenuIdsOfRole()` 事务覆盖写 role_menu，Service 按 perms 二次校验防越权。`RoleDao::insert_role` 回填自增 role_id 供紧接着写 role_menu。
- **只读策略**：普通用户在用户/菜单/角色管理只能看，所有写操作 UI `requireSuperAdmin` + Service `isSuperAdmin()` 静默兜底 + `Ok_clicked` 回调再兜一道。两个管理页闸门写法一致；按钮保留可见可点，点了才弹窗提醒。
- 防提权关键：`UserUpdataDlg` 的 `roleBox->setEnabled(isSuperAdmin())` + 提交前静默校验；`UserService::updateUser()` 业务层必须校验。
- **例外别加闸门**：`register_user`/`modify_password`（未登录）、`modify_xxx` 个人资料（账号自身流程）。
- 用 `Coating::popup()` 的页面 `showEvent()` 必须 `setViewPort(this)`。复用 `MsgBox` 每次 popup 前 `disconnect(box, nullptr, this, nullptr)`，否则 Ok 槽累积。

## 敏感词库（2026-11-25）
- `Common/Base/SensitiveWords.hpp` header-only：只读 `builtin()` + `words()` 内函数内静态 vector（跨 TU 共享、避开静态初始化顺序）。运行时 `add/remove/reset` 只改内存，退出恢复。
- API：`firstMatch()` 返回词库原词便于提示，`contains`/`matches`/`mask`。`normalize()` 去空白（含全角）与 `-_.·/\` 并转小写，挡「毛 泽-东」拆分绕过。
- 内置 **43 词**，三组：中国近现代领导人/历史人物、新中国当代领导人（习近平/李克强/温家宝/朱镕基等）、其他知名国家领导人（特朗普/川普、高市早苗、马克龙、普京等）。扩充直接在 `builtin()` 加 `QStringLiteral`，别在 UI 硬编码。
- 四个写入口：`register_user`（登录页昵称）、`insertUser`（账号+昵称都查）、`updateUser`（改昵称）、`modify_nickName`；`LoginPage` 注册分支提示命中的词，Service 返回 false 不抛异常（无 try-catch）。

## 数据层
- **删除 = 伪删除**：`UserDao::delete_user_by_id()` 和 `RoleDao` 都是 `UPDATE ... SET user_state = 0`，整行保留；函数名沿用，语义是停用。
- 注销 `UserDao::unsubscribe_user(id, password, con)`：一条参数化 `UPDATE ... SET user_state=0 WHERE id=? AND password=? AND user_state<>0`，靠 `numRowsAffected()>0` 判定；不用 `SqlUpdateBuilder`（不暴露行数）。`UserService::unsubscribe_self(password)` 的 id 强制取 `selfId()`。
- 密码**明文**存库（登录等值比对），别擅自引入哈希。
- Dao 方法都接受显式 `const QSqlDatabase& con`。测 DAO 传 `QSQLITE :memory:`，默认实参 `getConnection()` 不求值，不会连远程 MySQL（43.138.243.7）。

## 角色模块
- 表名 `` `role` `` 是 MySQL 8 关键字，`SqlBuilder::validIdentifier()` 会拒绝 → `RoleDao` 手写参数化 SQL，表名常量 `kRoleTableName` 定义在 `Dao/RoleDao.h`。DDL 按 `Role.hpp` 注释推定，写在 `RoleDao.h` 注释里；`D:/Desktop/role.sql` 只有 INSERT（`普通用户/common/1`、`超级管理员/admin/2`）。
- 内置超管角色在 `RoleService` 禁止删除/停用/改名/改权限标识，否则用户表 `remark` 的「超级管理员」悬空。
- 路由 `/system/management/role`（+ 别名和 default 兜底）；菜单表须有 `is_active=1` 记录才看得到入口。

## 管理端弹窗：新增/修改共用一套（2026-11-25）
- 三个管理模块各只留一个弹窗，靠切态区分：`UserAddDlg::setUser(nullptr/用户)`、`RoleAddDlg::setRole(nullptr/角色)`、`MenuAddDlg::setEditMenu(nullptr/菜单)`（另 `setMenus(树/父菜单)` 是新增入口）。三个弹窗统一发 `sig_saved()`，页面只在首次创建时 connect 一次。
- `UserAddDlg` 修改态：账号框禁用、密码框禁用（改密码走个人中心），两者的红色 `*` 随态去掉；角色框始终 `setEnabled(isSuperAdmin())` 防提权。`RoleAddDlg` 内置超管角色改名/标识/状态置灰。`MenuAddDlg` 修改态禁用上级菜单下拉，沿用原 `parent_id`（下拉里是名称，重名反查有歧义）；`power` 输入框这次补上写入 `menu->perms`。
- 复用同一个实例时 `setXxx()` **必须把所有控件完整重填/清空**（含 radio/checkbox、模型 `clear()`），否则上次残留。弹窗 Hide 被 Coating 摘 parent → 页面析构手动 `delete m_xxxDlg.data()`，别设 `WA_DeleteOnClose`。
- `.ui` 格式沿用：顶层 QWidget → plain QWidget `bg` → 行式字段 → `define`/`remove`；cpp 里 `setAttribute(Qt::WA_StyledBackground)`；必填项富文本 `rgb(255,0,0)` 红 `*`。
- **两套用户新增不能混用**：登录页 `register_user` 是昵称当参数 + 随机 12 位账号；管理端 `insertUser` → `UserDao::insert_user` 全字段自定义，`SqlInsertBuilder` 写入，空手机号/生日写 SQL NULL。
- 坑：`UserService::searchUser_name()` 要求账号 12 位，管理端查重必须直接调 Dao 同名方法，否则非 12 位账号漏检。

## 已知遗留
- 漏编的是 `Common/Widgets/FloatingLayout/FloatingLayout.h/.cpp`（全项目零引用）。四个旧编辑弹窗 `UserUpdataDlg`/`MenuUpdataDlg`/`RoleEditDlg`/`RoleUpdateDlg` 已于 2026-11-25 删除。
- 编译了但未用：`NavTreeDelegate`（未 setItemDelegate，qrc 无对应 arrow svg）、`HoverButton`、`Defer`、`Navigation::navigationChanged`、`MenuService::is_Perm`。
- `Module/Home/FunctionMenu/` 那份放错位置的副本已删除（2026-11-24，牢大操作），不要恢复；2026-11-20 曾用它逐字恢复被误还原的三个 cpp。
- `AddUser/`、`AddRole/`、`Module/Home/HelpCenter/` 仍是 git untracked，提交前 `git add`。
- README.md 是完整架构文档（目录结构/类清单/层次关系/调用链/所有权/遗留），改架构顺手同步它。
