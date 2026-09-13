#pragma once

#include <QtGlobal>
#include <limits>

struct UserConstant {
	inline static const char* TYPE_DIR{"D"};
    inline static const char* TYPE_BUTTON{"B"};
    inline static const char* TYPE_MENU{"M"};
    inline static const char* LAYOUT{ "Layout" };
    inline static const char* INNER_LINK{ "InnerLink" };
    inline static const char* PARENT_VIEW{ "ParentView" };
    inline static const char* NO_REDIRECT{ "noRedirect" };

	// 菜单ID段位：一级1~50，二级51~250，三级251+
	inline static constexpr quint32 ID_RANGE_LEVEL1_MIN{ 1 };
	inline static constexpr quint32 ID_RANGE_LEVEL1_MAX{ 50 };
	inline static constexpr quint32 ID_RANGE_LEVEL2_MIN{ 51 };
	inline static constexpr quint32 ID_RANGE_LEVEL2_MAX{ 250 };
	inline static constexpr quint32 ID_RANGE_LEVEL3_MIN{ 251 };
	inline static constexpr quint32 ID_RANGE_LEVEL3_MAX{ std::numeric_limits<quint32>::max() };
};