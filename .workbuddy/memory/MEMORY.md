# HdyStudentManager 项目约定

## 代码风格

- **include 顺序**：自定义头文件（`"xxx.h"`）必须写在库头文件（`<QWidget>`）之前。全项目统一，新增文件同样遵守。
- 实体类型（`User` / `Menu` / `RouterVo` / `MetaVo`）都是 `struct`，前置声明必须写 `struct`，不能写 `class`（MSVC 装饰名区分 V/U，会导致 LNK2019）。
- 界面类里的 `ui_xxx.h` 属于自定义头文件，跟其它 `"..."` 一起放前面。

## UI 设计准则（牢大定的，所有 .ui 必须遵守）

- **必须用一个 plain QWidget 作为背景容器**：根 widget 下先垫一层 QWidget（如 `bg` / `Function_zone`），白色背景、圆角等样式写在这层上，所有内容控件放进它的布局里；**控件不允许直接拼在顶层布局上**。
- 原因：顶层是 Ui 类的自定义 QWidget 子类，样式表背景默认不生效（需 WA_StyledBackground）；plain 子 QWidget 的样式表背景/圆角则直接生效。参考样板：MenuAddDlg.ui 的 widget_6、PersonallnfoPage.ui 的 Function_zone、UserUpdataDlg.ui 的 bg。

## 构建

- `vcvars64.bat` 依赖 `reg.exe`，被安全策略拦截；`out/_build.bat` 现已不在仓库。**实测可用的增量构建方式**（2026-11-10 验证通过）：在 PowerShell 里手动设 `INCLUDE` / `LIB` / `PATH`，然后跑
  `& 'D:\Program Files\Microsoft Visual Studio\2022\Enterprise\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe' -C 'D:\_Q2026\HdyStudentManager\out\build\debug' HdyStudentManager`。
  `INCLUDE` 需 MSVC `include` + SDK `ucrt/um/shared/winrt`；`LIB` 需 MSVC `lib\x64` + SDK `ucrt\x64/um\x64`；`PATH` 加 MSVC `bin\Hostx64\x64`、`D:\Qt\6.11.1\msvc2022_64\bin`、SDK `bin\10.0.26100.0\x64`。
- 如果用 cmd 脚本写这套环境，脚本必须纯 ASCII：cmd 按 GBK 读脚本，中文注释会串行导致变量丢失。
- MSVC 14.44.35207 + Windows Kits 10.0.26100.0 + Qt 6.11.1 msvc2022_64；VS 在 `D:\Program Files\Microsoft Visual Studio\2022\Enterprise`，cmake 在 `D:\CMake\bin`。
- `cl.exe` 输出带 `/showIncludes`，编译日志很长；过滤 `error|FAILED|\[\d+/\d+\]|ninja:` 就够。
- **严重坑（2026-11-10 实测）**：该 Ninja 构建目录的 MSVC 头文件依赖跟踪**完全失效** —— `ninja -t deps <任意 .obj>` 都显示 `#deps 0`。根因是**编码失配**：CMake 4.3.2 写进 `CMakeFiles/rules.ninja` 的 `msvc_deps_prefix = 注意: 包含文件:  ` 是 **UTF-8**（`e6b3a8…`），而中文版 `cl.exe` 的 `/showIncludes` 往 stdout 打的是 **GBK/CP936**；Ninja 按字节比前缀，永远对不上，所有 include 行被当普通输出丢弃。`VSLANG=1033` 实测无效（cl 仍输出中文，且 rules.ninja 未重生成仍写中文）。后果：**改 .h 不会触发依赖它的 .cpp 重编**，两个 TU 对同一个类的 `sizeof` 不一致 → `new T` 按旧大小分配、构造函数按新大小写成员 → 堆越界写，退出时 CRT 报 `HEAP CORRUPTION DETECTED`。
- **已根治（2026-11-10）**：`CMakeLists.txt` 在 `qt_add_executable` 前用 `file(GLOB_RECURSE)` 收全部项目 `.h/.hpp`（排除 `out/`、`.workbuddy/`），对 `PROJECT_SOURCES` 里所有 `.cpp` 设 `OBJECT_DEPENDS`。CMake 4.3 文档确认该属性在 Ninja 下生效：生成 `_unscanned_` 规则 + `build.ninja` 里 `|` 隐式依赖边，**与 cl 输出编码无关**。实测 `touch UserManagement.h` → `ninja -n` 显示 40 个 `.cpp` 全部待重编（含原先漏编的 HomePage.cpp.obj）。
- 重新 configure 一次后 `rules.ninja` 的 `msvc_deps_prefix` 变成 GBK 字节、与 cl 输出匹配，`ninja -t deps` 从 `#deps 0` 变 `#deps 360`；这是双保险但**别依赖**（换 UTF-8 环境 configure 可能又写回 UTF-8）。复核请用 `touch` 一个 .h + `ninja -n`，不要拿 `-t deps` 判断（可能残留 scanned 规则的历史数据）。
- 无需再手动 `-t clean`；新增 .h 须重新 configure（改 CMakeLists.txt 会自动触发）。
- 尽量别往窗口类的 .h 里加私有成员（会改变所有 include 它的 TU 的类布局）；能从 view 取的指针就别存成员。

## 对象所有权

- `Coating` 是 `Singleton<Coating>`（静态裸指针），`setViewPort()` 用 `setParent(view)` 挂进 Qt 对象树，退出时被 parent 的 children 列表 delete → `Singleton::instance()` 成野指针（日志特征 `~Singleton()class Coating`）。已在 `setViewPort()` 里 `connect(view, &QObject::destroyed, ...)`，在父对象删 children 之前 `setParent(nullptr)` 摘钩；切过视口时用 `m_viewPort != view` 守卫避免误摘。
- **坑**：`QEvent::Destroy` 不经过 `eventFilter`，在 `eventFilter` 里监听它无效（实测 `~Singleton()class Coating` 仍出现）；必须用 `QObject::destroyed` 信号。
- **两套所有权的分界线（牢大定，尽量用 C++ 智能指针）**：
  - **Qt 对象树托管的控件**（有 parent，或 `addWidget` 挂进 QStackedWidget）→ 只能用 `QPointer` 做**弱引用观察**，绝不能上 `unique_ptr` / `shared_ptr`（父对象和智能指针各 delete 一次 → double free）。例：`HomePage::m_pages`。
  - **无父对象的顶层窗口**（个人菜单弹出的独立界面）→ 用 `std::unique_ptr<QWidget>` **独占**，C++ 标准智能指针，兼容性好。例：`HomePage::m_personalPage`。
  - **`QPointer` 不是智能指针**，只是「对象销毁后自动置空」的观察者，不拥有所有权，别拿它当所有权方案。
  - **绝不要同时用 `Qt::WA_DeleteOnClose` 和 `unique_ptr`**：前者是 Qt 在 `close()` 时自己 delete，两者各删一次必堆破坏。用 `unique_ptr` 就要去掉它，此时 `close()` 只隐藏窗口，对象仍在槽位里，下次点击复用重新 `show()`。
- **个人菜单界面的单槽位模板（2026-11-17）**：`HomePage::showPersonalPage<T>(std::function<void(T*)> onCreated = {})`，定义放头文件末尾（模板必须可见）。`dynamic_cast<T*>` 判断「是不是同一个板块」→ 是则激活复用，否则 `m_personalPage.reset()` 自动销毁旧窗口再 `make_unique<T>()`，保证同时只开一个。`onCreated` 只在首次创建时调用，放该界面专属的信号连接，模板本身不依赖具体界面类。**新增板块 = 写好界面类 + 菜单里一行 `showPersonalPage<XxxPage>()`，不用加成员变量**。改动窗口类 .h 会触发全量重编（`OBJECT_DEPENDS` 已兜住），别信增量。

## 权限与弹窗

- **所有「当前登录用户」的判断一律收口在 `ContextHolder` 的静态 API**，别处不要再自己解 `instance()->getSelf()` 做身份判断：
  - `superAdminRole()` / `isSuperAdminRole(remark)` —— `"超级管理员"` 字面量的唯一来源，全项目只在 `ContextHolder.cpp` 出现一次；构建带 `-utf-8`，中文无编码失配。
  - `isLoggedIn()` / `isSuperAdmin()` / `isSelf(id)` / `selfId()`（未登录返回 -1）。
  - `requireSuperAdmin(action)` —— UI 权限闸门：是超管返回 true，否则弹窗提醒并返回 false。弹窗是函数内 `static QPointer<MsgBox>` 复用，不接 `Ok_clicked`，绝不会误触发写操作。
  - `getSelf()` 只在需要**读取/修改具体字段**时用（PersonallnfoPage 改属性、HomePage 读头像、LoginPage setSelf），别拿来做判断。
- **只读策略（2026-11-10 牢大定）**：普通用户在用户管理 / 菜单管理两个管理模块**只能看，不能做任何写操作**，超管才放行。所有写入口（含 `on_Add_clicked`、操作列「修改」、顶部 Add、`add_item`、批量删除、确认回调）统一 `requireSuperAdmin(action)`；业务层再 `isSuperAdmin()` 静默 `return false`：已覆盖 `UserService::delete_user_by_id` / `updateUser`、`MenuService::insertMenu/updateMenu/DeleteMenu`。内部 `Ok_clicked` 回调再兜一道（静默拒绝，不叠弹窗）。新增写操作照这个模式加。
- `UserService::updateUser()` 的权限校验是**堵提权的关键**：`UserUpdataDlg` 把 `roleBox` 写回 `user->remark`，业务层不拦，普通用户绕过 UI 就能把自己提成超管。`UserUpdataDlg` 另加 `roleBox->setEnabled(isSuperAdmin())` 和提交前静默校验。
- **例外（别误加闸门）**：`register_user` / `modify_password` 在登录页调用（尚未登录），`modify_xxx` 系列只允许改当前登录用户本人（`isLoggedIn` / `isSelf` 已校验），个人资料页改自己资料属「账号自身流程」，不归管理模块只读策略管；给它们加超管闸门会把注册功能废掉。
- 两个管理页的闸门调用形式保持一致；按钮保留可见可点，点了才弹窗提醒（牢大明确要求）。
- 任何用 `Coating::popup()` 的页面，都要在 `showEvent()` 里 `Coating::instance()->setViewPort(this)`：Coating 是全局单例，被别的页面挂走后切回来，弹窗会显示到别的页面上。参考 `Replenishing::showEvent`；`UserManagement`、`MenuMgrPage` 均已补上。
- 复用的 `MsgBox`（如 `m_msgBox`）每次 popup 前要 `QObject::disconnect(box.data(), nullptr, this, nullptr)` 再 connect，否则 `Ok_clicked` 槽会累积，点第 N 次触发 N 个回调。

## 数据层约定

- **删除用户 = 伪删除**（2026-11-17 牢大定）：`UserDao::delete_user_by_id()` 不再 `DELETE`，改为 `UPDATE Taoist_temple_user SET user_state = 0 WHERE id = ?`，**整行必须保留**。函数名沿用，语义已是「停用」。
- 注销用户：`UserDao::unsubscribe_user(id, password, con)` —— 一条参数化 `UPDATE ... SET user_state=0 WHERE id=? AND password=? AND user_state<>0`，靠 `numRowsAffected()>0` 判定成败（密码错 / 不存在 / 已注销都是 0 行），原子完成验密码 + 伪删除。没用 `SqlUpdateBuilder`，因为它不暴露受影响行数。
- Service 层 `UserService::unsubscribe_self(password)`：id 强制从 `ContextHolder::selfId()` 取，UI 只传密码，接口层面杜绝「传别人 id 注销别人」；属账号自身流程，不加超管闸门。
- 密码是**明文**存库（`register_user` / `LoginPage` 直接等值比对），注销沿用同一口径，别擅自引入哈希。
- Dao 方法都接受显式 `const QSqlDatabase& con`。测数据库逻辑时可传 `QSQLITE :memory:` 连接，**不会触发默认实参 `getConnection()` 里的远程 MySQL**（`43.138.243.7`）；显式传参时默认实参不求值。以后测 DAO 一律走这条路，别碰真实库。

## 角色模块（2026-11-20）

- 表名是 `` `role` ``（MySQL 8 关键字，必须反引号），`SqlBuilder::validIdentifier()` 会拒绝带反引号的表名 → `RoleDao` 手写参数化 SQL，不走 SqlBuilder；表名只定义在 `Dao/RoleDao.h` 的 `kRoleTableName`。
- 初始数据（`D:/Desktop/role.sql`，只有 INSERT 没有 CREATE TABLE）：`普通用户/common/1`、`超级管理员/admin/2`。建表 DDL 按 `Role.hpp` 列注释推定，写在 `RoleDao.h` 注释里。
- 角色删除也是**伪删除** `user_state=0`；内置超管角色在 `RoleService` 禁止删除/停用/改名称与权限标识（否则用户表 `remark` 的「超级管理员」悬空）。
- 路由 `/system/management/role`（另有 `/system/role` 等别名 + default 里含 `role` 兜底）；菜单表里必须有 `is_active=1` 的记录才能看到入口。
- `Module/Home/FunctionMenu/` 是放错位置的整份 FunctionMenu 副本，**未加入编译**，但保留了 2026-11-10 权限改动后的原版代码，2026-11-20 用它逐字恢复了被 git 误还原的三个 cpp。别删、也别登记进 CMakeLists.txt。
- **本机 SDK 在 `D:\Windows Kits\10`**（不是 C 盘默认位置）。手工设 `INCLUDE`/`LIB` 指错会让所有 TU 报 `C1083 无法打开 stddef.h`，别误判成代码问题。

## 已知遗留

- **更正（2026-11-20 复核）**：`Module/FunctionMenu/MenuMgrPage/UpdataMenu/` 下的 MenuUpdataDlg **已经**在 CMakeLists.txt 的 PROJECT_SOURCES 里（第 44–46 行），参与编译，但类本身是空壳（只有 setupUi）、菜单「修改」入口也没接它。旧记录说「没加入编译」是过期的，别再照抄。
- 真正未加入 CMakeLists.txt 的是 `Common/Widgets/FloatingLayout/FloatingLayout.h/.cpp`（含 Q_OBJECT 的完整类，全项目零引用）。
- 其它编译了但未使用的：`NavTreeDelegate`（未 setItemDelegate，引用的 `:/Resource/icons/arrow-*.svg` 没在 qrc 里）、`HoverButton`、`Defer`、`struct Role`、`Navigation::navigationChanged`、`MenuService::is_Perm`。
- `Module/FunctionMenu/UserManagement/AddUser/` 是空目录；`Module/Home/HelpCenter/`、`Domain/Entity/Role.hpp` 目前是 git untracked，提交前记得 add。
- README.md 于 2026-11-20 重写为完整架构文档（目录结构 / 类清单 / 层次与关系 / 调用链 / 所有权 / 遗留问题），以后改架构顺手同步它。
