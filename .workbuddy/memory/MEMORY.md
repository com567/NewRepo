# HdyStudentManager 项目约定

## 代码风格
- include：自定义 `"xxx.h"`（含 `ui_xxx.h`）在库头之前。
- `User/Menu/RouterVo/MetaVo/Role` 是 struct，前置声明写 class 会 LNK2019。

## UI 准则
- 顶层 widget 下垫 plain QWidget 承载白底圆角；顶层 QWidget 子类样式表背景默认不生效，cpp 里 `setAttribute(Qt::WA_StyledBackground)`。必填 `*` 红 `rgb(255,0,0)`。
- **禁止 `QSignalBlocker blocker(model)` 包住 `removeRows+appendRow`**：视图靠 `rowsInserted` 建行缓存，阻塞后 model 有数据但界面空白（"打开管理页看不到成员，刷新几次才有"）。批量更新用 `beginResetModel/endResetModel`；`clear()` 会清表头要重设。
- 空/加载/失败态统一 `ListStateOverlay`（parent=view）。`PagingDevice` 有跳页 + 每页条数，job 里 pageSize 按值捕获。
- 操作列 `ButtonDelegate`：一格一盒、按钮数可变、宽度均分（sizeHint=N×30），图标居中留 2.5px 且必须传 `QIcon`；高度按单元格算，**不能用表头高度**；列宽 `ResizeToContents` 必须在 `header()->restoreState()` 之后。删除用 `addDangerData`（悬停红），其它 `addDefaultData`。
- 搜索按钮统一 `QPushButton` 纯文字 + 同一份 QSS（`rgb(85,170,255)`/白字/`padding:5px 16px`/悬停 `rgb(0,85,255)`），不带图标；别写 `border:none`（抹掉默认内边距，文字贴边）。
- **弹窗主/次按钮 objectName 固定 `define`/`remove`**，这条跨界面规则写在 `Resources/qss/style.css`（蓝 `rgb(0,170,255)` 白字 → 悬停 `rgb(0,85,255)`；取消悬停 `rgb(200,200,200)`）。新弹窗沿用这两个名字即自动生效。
- **只有 `define`/`remove` 允许悬停变色**。禁止页面级/容器级通配 `QPushButton:hover`（曾用 `#bg`/`#widget_6`/`#UserMgrPageClass QPushButton:hover`，会让图标按钮、上传按钮悬停整块变蓝 —— 牢大明确要求改回来）。要按下反馈写 `:pressed`；图标按钮的悬停只换 svg，不改背景。
- **样式分层**：`style.css` 只放全局（`QTreeView`/`QToolTip`/`QMessageBox`/`#define`/`#remove`/勾选框指示器）；单界面专用样式（充值金额按钮、上传弹窗整块）一律写该界面 `.ui` 顶层 `styleSheet`。
- 记住密码 `PasswordObfuscation`（`enc:`+XOR/Base64，非真加密）。
- **输入框下方红色提示**：`rgb(255,0,0)` 的 `QLabel` 必须常驻占位（`minimumHeight=16`），且所在行用 `QGridLayout`（提示单独占一行）。横排 `QHBoxLayout` 里插提示行会把同排其它控件往下挤，看着像错位。
- **邮箱统一 `@91.com`**：校验/规范化/提示文案全走 `Common/Utils/EmailValidator.hpp`（`isValid` 空值放行、`normalized` 域名小写、`errorText`），界面 + Service 双拦，别再写第二份正则。
- **敏感词 = 所有文本字段的硬闸门**：弹窗点确定时 `SensitiveGuard::hit({ {字段名, 文本}... }, this, true)` → 命中弹 `MsgBox::Warning` 并 return；`MsgBox` 有 `Closed()` 信号，警告框关掉后要把弹窗 `popup` 回去。密码/手机号/邮箱不过词库。Service 三个写入口 throw 兜底。
- **上传文件 = `UploadFiles` 弹窗 + `FileTransfer` 任务**（本地落盘 `profilePath()/uploads`，无 Qt Network，接服务端只改 `run()` 读写循环）。`QThreadPool::start(new FileTransfer)` + `setAutoDelete`，**不能有 parent**；取消必须删半截文件、同名加 ` (n)` 且重名判定加锁、最后用 `target.size()` 核对。入口 `UserMgrPage::on_upload_files_clicked`。图标全走 Resources 里 iconfont 导出的 svg，不用 `QFileIconProvider`。
- **手写 `.ui` 三个坑**：① `<spacer>` 默认 Expanding，固定间距必须写 `sizeType=Fixed`，否则内容整体下坠；② 两个 Expanding 也不 1:1 分，居中要在 cpp `setStretch(0,1)`/`setStretch(count()-1,1)`；③ `<cursorShape>` 只写 `PointingHandCursor`（写 `Qt::PointingHandCursor` 会被 uic 拼成双层前缀），而 `<enum>` 要写完整限定名。改完必看 `ui_*.h` 实际生成结果。

## 构建
- 设 MSVC `PATH/INCLUDE/LIB`（`VC\Tools\MSVC\14.44.35207`、SDK `D:\Windows Kits\10\10.0.26100.0`）后跑 `...\CMake\Ninja\ninja.exe -C out\build\debug HdyStudentManager`。Qt 6.11.1 msvc2022_64。
- `/showIncludes` 是 GBK → 漏依赖。已用 `GLOB_RECURSE` 收 `.h/.hpp` + `OBJECT_DEPENDS`；**新增 .h 必须重新 configure**。
- **改 .ui 一律全量重生成**：uic 重产 `ui_*.h` 后 ninja 常回 `no work to do`，obj 还是旧 QSS。做法：删 `out/build/debug/HdyStudentManager_autogen` + `CMakeFiles/HdyStudentManager.dir` 下全部 `*.obj` 再 build（全量 57 步）。核验 `.ui` 数 == `ui_*.h` 数（19）且每个 obj 时间 ≥ 对应 ui 头。
- 日志过滤 `error C|error LNK|FAILED|\[\d+/\d+\]`；cmd 脚本纯 ASCII；别往窗口类 .h 加私有成员。

## 对象所有权
1. 有 Qt parent 的裸指针（`new QLabel(this)`、`appendRow(new QStandardItem)`、`setItemDelegate(new X(view))`、`setView(new QTreeView)`）→ 父对象接管，改智能指针即双删。
2. 无 parent 且跨函数存活的观察指针 → `QPointer` + 显式释放；`Qt::Popup` 点外面只 hide 不 close，必须"下次创建前 + 析构时" `deleteLater`。
3. 纯 C++ 对象与 `Ui::XxxClass` → `make_unique`（19 个界面类已全改完）。
- 仅两处例外：`QThreadPool::start(new DbXxxTask)`（`setAutoDelete` 接管，unique_ptr 返回即析构→UAF）、`Singleton::instance()`（静态析构顺序不可靠，交 OS）。
- `Coating::popup()` 会 `setParent(Coating)` 并记 `m_popWidget`；**释放前必须 `Coating::dismiss(x)`**（断 eventFilter/parent/记录），否则遮罩 resize 解引用野指针。Hide 时 Coating 自己摘 parent，页面析构仍要手动 `delete m_xxxDlg.data()`，`m_msgBox`/`m_batchDeleteBox` 同理；不要 `WA_DeleteOnClose`。用 popup 的页面 `showEvent()` 要 `setViewPort(this)`；复用 MsgBox 每次先 `disconnect(box,nullptr,this,nullptr)`。
- `HomePage` 登录后 `make_unique` 重建；构造会抢 NotifyTip 视口，MainWindow 建完/析构后 `setViewPort(this)`。
- 资源三方对齐：`Resource.qrc` == 源码 `:/Resources/...` == 磁盘；复查 `out/_rescheck/check_resources.py`。默认头像 `:/Resources/man.jpg`。

## 权限
- 身份判断全走 `ContextHolder` 静态 API（`isSuperAdmin/isSelf/selfId/requireSuperAdmin/confirmSuperAdminWrite(Async)/permissionHelpText`）；新增角色 key 必须加进去。角色名字面量也收口：`superAdminRole()/teacherRole()/normalRole()`。
- 菜单按角色过滤：`MenuDao::GetMenuListByUserId`（common 按 `perms` 放行非 admin 菜单，perms=admin 子树仅 admin/teacher 可见）。teacher 只读，写操作 `isSuperAdmin()` 兜底。
- **用户 ↔ 角色两表一个事实，必须同事务成对写**：`user.remark` 存角色名（写权限唯一依据，普通用户 NULL）、`role_user` 存 `role_id`（归属，菜单兜底认 admin/teacher）。五条路径全覆盖：新增/修改用户、自助注册、角色分配、删角色。角色名 → `role_id` 一律 `RoleDao::search_by_name()` 回表查，**禁止写死 1/2/3**。`insert_user` 用 `SqlInsertBuilder::lastInsertId()` 回填 `user->id`，否则同事务绑不了角色。
- 用户弹窗角色下拉 = 三档内置（普通用户/超级管理员/教职员工），`itemData` 存角色名（普通用户空串），保存读 `currentData()` 不按下标；编辑到自定义角色的用户追加一项原样保留，避免静默降级。
- **超管写操作先过身份验证**（`Common/Widgets/Authentication`）：一次登录验一次，`ContextHolder::setSelf/clearSelf` 里 `resetSession()` 清零，状态只在内存（不落盘/不进 Redis）。两个入口：`confirmSuperAdminWrite(Async)` 内部已接「权限 → 验证 → 警告框 → 写库」；页面自己弹 MsgBox 再 `AsyncDb::run` 的，把 `AsyncDb::run` 换成 `Authentication::runVerifiedWrite(action, this, job, done)`（参数顺序一致）。**新写操作别直接 `AsyncDb::run`**。**密码校验不查库**：先比内存 `getSelf()->password`（改密码只在登录页发生，那时无 self，所以内存天然准），对不上查 `UserService::UserList()` 的用户列表缓存（Redis 命中即返回，缓存带 password 字段），命中后纠正内存；别用 `searchUser_name`（带 12 位约束）。取消/×/Esc 零副作用。**个人中心改自己资料与注销明确不走这道闸门**（牢大点名要求，`PersonallnfoPage` 类注释写死了）。
- **Coating 遮罩必须盖整窗**：`popup()` 把遮罩挂到 `setViewPort` 那个页面的**顶层窗口**（页面只占内容区，导航栏/顶栏在外，挂页面上点导航就能切页并把遮罩连弹窗一起藏掉）。显示期间在 `qApp` 挂 FocusIn 过滤器锁焦点（Tab 是窗口级焦点链），`hide` 时 `removeEventFilter`。`setEscapeCloses(false)` 禁 Esc 收遮罩（验证框用，`releasePopup` 复位 true）。支持叠放：新弹窗追加进 `m_popups` 并 raise，上层 hide 回退到列表里**还可见**的下层，全没了才收遮罩。

## 异步数据库（唯一入口）
- **铁律：能在内存查到的绝不查库**。搜索/过滤/查重/下拉一律基于内存全量（`m_allMenus`/`m_allDepts`/`m_pageCache`），只有首次加载与写后刷新才查。
- 全走 `Common/Utils/AsyncDbTask.hpp`：`AsyncDb::run`（写）、`query<T>`（读）、`Serial`（**类必须在 namespace AsyncDb 内**）。job 在 QThreadPool，done 用 QueuedConnection；lambda 按值捕获，禁止读 this、禁止碰 QWidget/model。`getConnection()` 按线程隔离。

## 数据层
- 删除 = 伪删除（`state=0`），行不删 → 主键不复用。
- **树形删除只允许叶子，超管也不行**：页面用未过滤全量树先拦（页面节点是浅拷贝，children 可能被裁空），Service/`hasChildren` 查库兜底；批量是整批拒绝不是跳过。树勾选走首列原生 `CheckStateRole` + `TreeCheckDelegate.h`，只给叶子 `ItemIsUserCheckable`。
- Dao 都收显式 `const QSqlDatabase& con`（可 `QSQLITE :memory:` 测）。`role` 是 MySQL 关键字，`RoleDao` 手写参数化 SQL。跨表事务必须同一 con。
- 部门：三级 ID `1 / [2,50] / [51,max]`，四级不入库，`ancestors` 由 Service 维护，修改态锁上级下拉。**显示顺序 `order_num` 不由用户填**：`insertDept` 按同级已有最大 +1 推导（`MaxOrderNum` 不过滤 `is_deleted`，删过也不复用号），弹窗只做只读预览（首屏 `GetDeptTreeWithOrders` 带回 `m_maxOrderNums`，切上级查表即算，不查库）。角色：`role_user` + `user.remark` 双表，一个用户只能一个角色；admin/teacher 禁止删/停用/改名。
- 两套用户新增不能混用：登录 `register_user`（随机 12 位账号）vs 管理端 `insertUser`。**两头都不让人填账号**：`insertUser` 里 `userName` 为空即 `CaptchaMaker::RandomAccount()` 生成 12 位数字并查重重试（最多 20 次），弹窗新增态整行隐藏账号；修改态只读展示。注册也走 `RoleUserDao::registerUserWithRole`（user + role_user 同事务）。Excel 批量导入模板同样没有账号列。敏感词 `SensitiveWords.hpp`，写入口 `register_user/insertUser/updateUser/modify_nickName`。

## 已知遗留
- `AddUser/`、`AddRole/`、`Module/Home/HelpCenter/` git untracked；`IconButton` 保留但无页面使用。README.md 是完整架构文档，改架构顺手同步。
