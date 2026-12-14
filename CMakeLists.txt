cmake_minimum_required(VERSION 3.16)
project(HdyStudentManager LANGUAGES CXX)

include(qt.cmake)
set(CMAKE_AUTORCC ON)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)


include_directories(${PROJECT_SOURCE_DIR}/include)
include_directories(${PROJECT_SOURCE_DIR})


# 项目已全面使用 Qt6（qt_standard_project_setup / QAnyStringView 等），不再兼容 Qt5
find_package(Qt6 REQUIRED COMPONENTS Core Gui Sql Widgets)
qt_standard_project_setup()

# redis-plus-plus + hiredis：D:\md\redis\install 下已编译好的 x64 静态库，
# 用静态版 redis++_static 避免随 exe 部署 redis++.dll。
list(APPEND CMAKE_PREFIX_PATH "D:/md/redis/install")
find_package(hiredis CONFIG REQUIRED)
find_package(redis++ CONFIG REQUIRED)

set(PROJECT_SOURCES
    main.cpp
    Resource.qrc
    HdyStudentManager.rc
    MainWindow.ui
    MainWindow.h
    MainWindow.cpp
    ContextHolder.h
    ContextHolder.cpp

    Module/Login/LoginPage.ui
    Module/Login/LoginPage.h
    Module/Login/LoginPage.cpp

    Module/FunctionMenu/Manage/MenuMgrPage/MenuMgrPage.h
    Module/FunctionMenu/Manage/MenuMgrPage/MenuMgrPage.cpp
    Module/FunctionMenu/Manage/MenuMgrPage/MenuMgrPage.ui
    Module/FunctionMenu/Manage/MenuMgrPage/AddMenu/MenuAddDlg.h
    Module/FunctionMenu/Manage/MenuMgrPage/AddMenu/MenuAddDlg.cpp
    Module/FunctionMenu/Manage/MenuMgrPage/AddMenu/MenuAddDlg.ui

    Module/FunctionMenu/Manage/UserMgrPage/UserMgrPage.h
    Module/FunctionMenu/Manage/UserMgrPage/UserMgrPage.cpp
    Module/FunctionMenu/Manage/UserMgrPage/UserMgrPage.ui
	Module/FunctionMenu/Manage/UserMgrPage/AddUser/UserAddDlg.h
	Module/FunctionMenu/Manage/UserMgrPage/AddUser/UserAddDlg.cpp
	Module/FunctionMenu/Manage/UserMgrPage/AddUser/UserAddDlg.ui

	Module/FunctionMenu/Manage/RoleMgrPage/RoleMgrPage.h
	Module/FunctionMenu/Manage/RoleMgrPage/RoleMgrPage.cpp
	Module/FunctionMenu/Manage/RoleMgrPage/RoleMgrPage.ui
	Module/FunctionMenu/Manage/RoleMgrPage/AddRole/RoleAddDlg.h
	Module/FunctionMenu/Manage/RoleMgrPage/AddRole/RoleAddDlg.cpp
	Module/FunctionMenu/Manage/RoleMgrPage/AddRole/RoleAddDlg.ui
	Module/FunctionMenu/Manage/RoleMgrPage/AddRole/AssignRole/AssignRole.h
	Module/FunctionMenu/Manage/RoleMgrPage/AddRole/AssignRole/AssignRole.cpp
	Module/FunctionMenu/Manage/RoleMgrPage/AddRole/AssignRole/AssignRole.ui

	Module/FunctionMenu/Manage/DeptMgrPage/DeptMgrPage.h
	Module/FunctionMenu/Manage/DeptMgrPage/DeptMgrPage.cpp
	Module/FunctionMenu/Manage/DeptMgrPage/DeptMgrPage.ui
	Module/FunctionMenu/Manage/DeptMgrPage/AddDept/DeptAddDlg.h
	Module/FunctionMenu/Manage/DeptMgrPage/AddDept/DeptAddDlg.cpp
	Module/FunctionMenu/Manage/DeptMgrPage/AddDept/DeptAddDlg.ui


    Module/FunctionMenu/Replenishing/Replenishing.h
    Module/FunctionMenu/Replenishing/Replenishing.cpp
    Module/FunctionMenu/Replenishing/Replenishing.ui
    Module/FunctionMenu/Replenishing/PayDlg.h
    Module/FunctionMenu/Replenishing/PayDlg.cpp
    Module/FunctionMenu/Replenishing/PayDlg.ui


    Module/Home/Home.h
    Module/Home/Home.cpp
    Module/Home/Home.ui
    Module/Home/HomePage.ui
    Module/Home/HomePage.h
    Module/Home/HomePage.cpp
	Module/Home/HelpCenter/HelpCenter.ui
	Module/Home/HelpCenter/HelpCenter.h
	Module/Home/HelpCenter/HelpCenter.cpp
    Module/Home/Personallnfo/PersonallnfoPage.ui
    Module/Home/Personallnfo/PersonallnfoPage.h
    Module/Home/Personallnfo/PersonallnfoPage.cpp
    
    Common/Delegate/NavTreeDelegate.h
    Common/Delegate/NavTreeDelegate.cpp
    Common/Delegate/MappingDelegate.h
    Common/Delegate/MappingDelegate.cpp
    Common/Delegate/ButtonDelegate.h
    Common/Delegate/ButtonDelegate.cpp
    Common/Delegate/TreeCheckDelegate.h

    Common/Notify/NotifyTipBox.h
    Common/Notify/NotifyTipBox.cpp
    Common/Notify/NotifyTipManager.h
    Common/Notify/NotifyTipManager.cpp

    Common/Widgets/ClickLabel.h
    Common/Widgets/ClickLabel.cpp
    Common/Widgets/AvatarChoose/AvatarChoose.h
    Common/Widgets/AvatarChoose/AvatarChoose.cpp
    Common/Widgets/AvatarChoose/AvatarChoose.ui
    Common/Widgets/AvatarChoose/AvatarChooseBox.h
    Common/Widgets/AvatarChoose/AvatarChooseBox.cpp
    Common/Widgets/NavigationMenu/Navigation.cpp
    Common/Widgets/NavigationMenu/Navigation.h
    Common/Widgets/Breadcrumb/BreadcrumbBar.cpp
    Common/Widgets/Breadcrumb/BreadcrumbBar.h
    Common/Widgets/MsgBox/MsgBox.h
    Common/Widgets/MsgBox/MsgBox.cpp
    Common/Widgets/MsgBox/MsgBox.ui
    Common/Widgets/ComboBox.h
    Common/Widgets/ComboBox.cpp
    Common/Widgets/PermissionCombo.hpp
    Common/Widgets/HoverButton.h
    Common/Widgets/HoverButton.cpp
    Common/Widgets/IconButton/IconButton.h
    Common/Widgets/IconButton/IconButton.cpp
	Common/Widgets/PagingDevice/PagingDevice.cpp
	Common/Widgets/PagingDevice/PagingDevice.h
	Common/Widgets/ListStateOverlay/ListStateOverlay.h
	Common/Widgets/ListStateOverlay/ListStateOverlay.cpp
	Common/Widgets/UploadFiles/UploadFiles.h
	Common/Widgets/UploadFiles/UploadFiles.cpp
	Common/Widgets/UploadFiles/UploadFiles.ui
	Common/Widgets/UploadFiles/UploadFileItem.h
	Common/Widgets/UploadFiles/UploadFileItem.cpp
	Common/Widgets/Authentication/Authentication.h
	Common/Widgets/Authentication/Authentication.cpp
	Common/Widgets/Authentication/Authentication.ui



    Common/Utils/StringUtils.h
    Common/Utils/StringUtils.cpp
    Common/Utils/CaptchaMaker.h
    Common/Utils/CaptchaMaker.cpp
    Common/Utils/Coating.h
    Common/Utils/Coating.cpp
    Common/Utils/AsyncDbTask.hpp
    Common/Utils/FileTransfer.h
    Common/Utils/FileTransfer.cpp
    Common/Utils/EmailValidator.hpp
    Common/Utils/SensitiveGuard.hpp
    Common/Utils/Utils.h
    Common/Utils/Utils.cpp

    Common/Redis/RedisCache.h
    Common/Redis/RedisCache.cpp
    Common/Redis/CacheCodec.hpp

    Common/Config/Config.h
    Common/Config/Config.cpp

    Dao/MenuDao.h
    Dao/MenuDao.cpp
    Dao/DeptDao.h
    Dao/DeptDao.cpp
    Dao/UserDao.h
    Dao/UserDao.cpp
    Dao/DatabaseMap.h
    Dao/DatabaseMap.cpp
    Dao/RoleDao.h
    Dao/RoleDao.cpp
    Dao/RoleMenuDao.h
    Dao/RoleMenuDao.cpp
    Dao/RoleUserDao.h
    Dao/RoleUserDao.cpp
    Domain/Entity/RoleMenu.hpp
    Dao/SqlBuilder.hpp

    Service/UserService.h
    Service/UserService.cpp
    Service/MenuService.h
    Service/MenuService.cpp
    Service/DeptService.h
    Service/DeptService.cpp
    Service/RoleService.h
    Service/RoleService.cpp
    
)

# 中文版 cl.exe 的 /showIncludes 输出为 GBK，与 rules.ninja 里 UTF-8 的
# msvc_deps_prefix 不匹配，Ninja 采集不到头文件依赖（-t deps 恒为 #deps 0）。
# 显式给每个 .cpp 挂上全部项目头文件：改 .h 必定触发重编，避免不同 .obj
# 对同一个类的 sizeof 认知不一致，导致 new T 按旧大小分配、构造函数按新大小写。
file(GLOB_RECURSE _all_headers "${PROJECT_SOURCE_DIR}/*.h" "${PROJECT_SOURCE_DIR}/*.hpp")
list(FILTER _all_headers EXCLUDE REGEX "/(out|\\.workbuddy)/")
set(_cpp_sources ${PROJECT_SOURCES})
list(FILTER _cpp_sources INCLUDE REGEX "\\.cpp$")
set_source_files_properties(${_cpp_sources} PROPERTIES OBJECT_DEPENDS "${_all_headers}")

qt_add_executable(${PROJECT_NAME} ${PROJECT_SOURCES})

set_target_properties(${PROJECT_NAME}
    PROPERTIES
        WIN32_EXECUTABLE FALSE
)

target_link_libraries(${PROJECT_NAME}
    PUBLIC
        Qt::Core
        Qt::Gui
        Qt::Sql
        Qt::Widgets
        redis++::redis++_static
)

