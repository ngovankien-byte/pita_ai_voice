#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace pita::ui {

struct PitaTheme {
    bool isDark = true;

    juce::Colour bgRoot;
    juce::Colour bgPanel;
    juce::Colour bgCard;
    juce::Colour bgInput;
    juce::Colour borderSubtle;

    juce::Colour textPrimary;
    juce::Colour textSecondary;

    juce::Colour neonPurple;
    juce::Colour electricBlue;
    juce::Colour neonPink;
    juce::Colour meterGreen;
    juce::Colour meterYellow;
    juce::Colour meterRed;

    static PitaTheme dark() {
        return {
            true,
            juce::Colour(0xff08090f), // Đen sâu phòng thu
            juce::Colour(0xff10121d),
            juce::Colour(0xff161928),
            juce::Colour(0xff1d2136),
            juce::Colour(0xff2c3150),
            juce::Colour(0xfff4f6ff),
            juce::Colour(0xff9aa3c7),
            juce::Colour(0xffa855f7), // Tím neon
            juce::Colour(0xff00e5ff), // Xanh điện tử
            juce::Colour(0xffec4899),
            juce::Colour(0xff22c55e),
            juce::Colour(0xfffacc15),
            juce::Colour(0xffef4444)
        };
    }

    static PitaTheme light() {
        return {
            false,
            juce::Colour(0xfff2f4fa),
            juce::Colour(0xffffffff),
            juce::Colour(0xffe9edf8),
            juce::Colour(0xffdde3f3),
            juce::Colour(0xffc2cbe4),
            juce::Colour(0xff111424),
            juce::Colour(0xff4a5475),
            juce::Colour(0xff7e22ce), // Tím đậm tương phản cao
            juce::Colour(0xff0284c7), // Xanh điện tử sáng
            juce::Colour(0xffdb2777),
            juce::Colour(0xff16a34a),
            juce::Colour(0xffca8a04),
            juce::Colour(0xffdc2626)
        };
    }
};

} // namespace pita::ui
