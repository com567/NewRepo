# HdyStudentManager 项目约定

## 代码风格

- **include 顺序**：自定义头文件（`"xxx.h"`）必须写在库头文件（`<QWidget>`）之前。全项目统一，新增文件同样遵守。
- 实体类型（`User` / `Menu` / `RouterVo` / `MetaVo`）都是 `struct`，前置声明必须写 `struct`，不能写 `class`（MSVC 装饰名区分 V/U，会导致 LNK2019）。
- 界面类里的 `ui_xxx.h` 属于自定义头文件，跟其它 `"..."` 一起放前面。

## 构建

- `vcvars64.bat` 依赖 `reg.exe`，被安全策略拦截；用 `out/_build.bat`（手写 INCLUDE/LIB/PATH）整包构建。
- 该 bat 必须是纯 ASCII：cmd 按 GBK 读脚本，中文注释会串行导致变量丢失。
- MSVC 14.44.35207 + Windows Kits 10.0.26100.0，VS 在 `D:\Program Files\Microsoft Visual Studio\2022\Enterprise`，cmake 在 `D:\CMake\bin`。

## 已知遗留

- `Module/FunctionMenu/MenuMgrPage/UpdataMenu/` 下的 MenuUpdataDlg 没加进 CMakeLists.txt 的 PROJECT_SOURCES，实际不参与编译。
