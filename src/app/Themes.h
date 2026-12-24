// Colours of the themes (Material 3 roles), light and dark. The ones of the
// mobile app come from its resources; "default" follows the accent of the system.
#pragma once

namespace ui {

struct Palette {
    const char *primary, *onPrimary, *primaryContainer, *onPrimaryContainer, *secondaryContainer, *onSecondaryContainer,
        *background, *onBackground, *surface, *onSurface, *surfaceVariant, *onSurfaceVariant, *outline;
};
struct Theme {
    const char *id, *title; // title: key of its name
    Palette light, dark;
};

inline constexpr Theme kThemes[] = {
    // The three of this program: the mark, and the two effects it adds.
    {"bessel", "x_theme_bessel",
     {"#00658e", "#ffffff", "#c7e7ff", "#001e2e", "#bff1e3", "#00201a", "#f8fbff", "#0f1e2e", "#f8fbff", "#0f1e2e", "#dce3ea", "#40484e", "#70787f"},
     {"#4cc9f0", "#003546", "#004d64", "#bee9ff", "#0b4f45", "#8ff5dc", "#0f1e2e", "#dce6f0", "#0f1e2e", "#dce6f0", "#2a3b4d", "#bdc8d3", "#87929d"}},
    {"magma", "x_theme_magma",
     {"#a83a00", "#ffffff", "#ffdbcd", "#380d00", "#ffddb5", "#2a1800", "#fffbff", "#231917", "#fffbff", "#231917", "#f5ded6", "#53433e", "#85736d"},
     {"#ff8f5c", "#5a1b00", "#7f2b00", "#ffdbcd", "#5e4100", "#ffddb5", "#1c1210", "#f0dfda", "#1c1210", "#f0dfda", "#53433e", "#d8c2bb", "#a08c86"}},
    {"aurora", "x_theme_aurora",
     {"#006c4c", "#ffffff", "#89f8c7", "#002114", "#e9ddff", "#22005d", "#fbfdf9", "#191c1a", "#fbfdf9", "#191c1a", "#dbe5dd", "#404943", "#707973"},
     {"#6cdbac", "#003825", "#005138", "#89f8c7", "#4f378b", "#e9ddff", "#10141c", "#dee3ea", "#10141c", "#dee3ea", "#3a4450", "#c0c9d4", "#8a939e"}},
    {"greenapple", "theme_greenapple",
     {"#006d2f", "#ffffff", "#96f8a9", "#002109", "#96f8a9", "#002109", "#fbfdf7", "#1a1c19", "#fbfdf7", "#1a1c19", "#dde5da", "#414941", "#717970"},
     {"#7adb8f", "#003915", "#005322", "#96f8a9", "#005322", "#96f8a9", "#1a1c19", "#e1e3dd", "#1a1c19", "#e1e3dd", "#414941", "#c1c8be", "#8b9389"}},
    {"strawberry", "theme_strawberrydaiquiri",
     {"#b61e40", "#ffffff", "#e8727b", "#40000d", "#ffdadd", "#40000d", "#fcfcfc", "#201a1a", "#fcfcfc", "#201a1a", "#f4dddd", "#534344", "#857374"},
     {"#ffb2b9", "#67001b", "#91002a", "#ffdadd", "#91002a", "#ffdadd", "#201a1a", "#ecdfdf", "#201a1a", "#ecdfdf", "#534344", "#d7c1c2", "#a08c8d"}},
    {"honey", "theme_honey",
     {"#885200", "#ffffff", "#ffc996", "#2b1700", "#ffdbc8", "#321300", "#fffbff", "#1f1b16", "#fffbff", "#1f1b16", "#f1dfd0", "#50453a", "#827568"},
     {"#ffb869", "#482900", "#673d00", "#ffdcbb", "#753400", "#ffdbc8", "#1f1b16", "#ebe1d9", "#1f1b16", "#ebe1d9", "#50453a", "#d4c4b5", "#9d8e81"}},
    {"tealturquoise", "theme_tealturquoise",
     {"#008080", "#ffffff", "#008080", "#ffffff", "#bfdfdf", "#008080", "#fafafa", "#050505", "#fafafa", "#050505", "#dae5e2", "#050505", "#6f7977"},
     {"#40e0d0", "#000000", "#40e0d0", "#000000", "#18544e", "#40e0d0", "#202125", "#dfdeda", "#202125", "#dfdeda", "#3f4947", "#dfdeda", "#899391"}},
    {"yinyang", "theme_yinyang",
     {"#000000", "#ffffff", "#000000", "#ffffff", "#aaaaaa", "#0c0c0c", "#fdfdfd", "#222222", "#fdfdfd", "#222222", "#cccccc", "#515151", "#838383"},
     {"#ffffff", "#5a5a5a", "#ffffff", "#000000", "#717171", "#e4e4e4", "#1e1e1e", "#e6e6e6", "#1e1e1e", "#e6e6e6", "#4e4e4e", "#d1d1d1", "#999999"}},
    {"yotsuba", "theme_yotsuba",
     {"#ae3200", "#ffffff", "#fbc6b6", "#3a0b00", "#ffdbd0", "#3a0b00", "#fffbff", "#3d0700", "#fffbff", "#3d0700", "#f5ded7", "#53433f", "#85736e"},
     {"#ffb59e", "#5e1700", "#852400", "#ffdbd0", "#852400", "#ffdbd0", "#3d0700", "#ffdad2", "#3d0700", "#ffdad2", "#53433f", "#d8c2bc", "#a08c87"}},
    {"tidalwave", "theme_tidalwave",
     {"#006780", "#ffffff", "#b4d4df", "#001f28", "#b8eaff", "#001f28", "#fdfbff", "#001c3b", "#fdfbff", "#001c3b", "#dce4e8", "#40484c", "#70787c"},
     {"#5ed4fc", "#003544", "#004d61", "#b8eaff", "#004d61", "#b8eaff", "#001c3b", "#d5e3ff", "#001c3b", "#d5e3ff", "#40484c", "#bfc8cc", "#8a9296"}},
};

} // namespace ui
