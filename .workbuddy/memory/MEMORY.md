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

## 已知遗留

- `Module/FunctionMenu/MenuMgrPage/UpdataMenu/` 下的 MenuUpdataDlg 没加进 CMakeLists.txt 的 PROJECT_SOURCES，实际不参与编译。
