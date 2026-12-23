#pragma once

#include <QString>

class QApplication;

namespace ork::ui::theme {

inline constexpr const char* kCanvas = "#F6F4EF";
inline constexpr const char* kSurface = "#FFFFFF";
inline constexpr const char* kSurfaceAlt = "#FBFAF7";
inline constexpr const char* kSidebar = "#FBFAF7";
inline constexpr const char* kText = "#1F2A30";
inline constexpr const char* kTextMuted = "#64707A";
inline constexpr const char* kTextFaint = "#8E9AA2";
inline constexpr const char* kAccent = "#2F6B5A";
inline constexpr const char* kAccentHover = "#255548";
inline constexpr const char* kAccentPressed = "#1E463B";
inline constexpr const char* kAccentSoft = "#E7F0EC";
inline constexpr const char* kWarning = "#9A3F07";
inline constexpr const char* kDanger = "#B42318";
inline constexpr const char* kBorder = "#E5E1D8";
inline constexpr const char* kBorderStrong = "#D5D0C4";
inline constexpr const char* kNavHover = "#F0EEE8";

void applyTheme(QApplication& app);
QString buildStylesheet();

} // namespace ork::ui::theme
