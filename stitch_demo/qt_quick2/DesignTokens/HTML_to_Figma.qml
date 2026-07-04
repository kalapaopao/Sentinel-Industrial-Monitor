pragma Singleton

import QtQuick

QtObject {
    id: hTML_to_Figma

    property HTML_to_FigmaTheme activeTheme: mode_1
    property HTML_to_FigmaColors colors: activeTheme.colors
    property HTML_to_FigmaNumbers numbers: activeTheme.numbers
    property HTML_to_FigmaStrings strings: activeTheme.strings

    property HTML_to_FigmaTheme mode_1: HTML_to_FigmaTheme {
        colors: HTML_to_FigmaColors {
            color_Black_Black_0_: "#00000000"
            color_Black_Black_1: "#000000"
            color_Black_Black_1_: "#03000000"
            color_Black_Black_25_: "#40000000"
            color_Black_Black_40_: "#66000000"
            color_Black_Black_4_: "#0a000000"
            color_Black_Black_5_: "#0d000000"
            color_Black_Black_60_: "#99000000"
            color_Black_Judge_Gray_9_1: "#544433"
            color_Black_Judge_Gray_9_20_: "#33544433"
            color_Black_Judge_Gray_9_40_: "#66544433"
            color_Black_Judge_Gray_9_50_: "#80544433"
            color_Black_Judge_Gray_9_60_: "#99544433"
            color_Black_Judge_Gray_9_70_: "#b2544433"
            color_Black_Mine_Shaft_25: "#2a2a2a"
            color_Black_Woodsmoke_36: "#1a1a1a"
            color_Black_Woodsmoke_39: "#1b1b1b"
            color_Brown_Brown_4_1: "#954a00"
            color_Brown_Brown_4_10_: "#1a954a00"
            color_Brown_Brown_4_40_: "#66954a00"
            color_Brown_Brown_4_5_: "#0d954a00"
            color_Brown_Cumin_20_1: "#99461f"
            color_Brown_Cumin_20_80_: "#cc99461f"
            color_Brown_Monza_26: "#ba1a1a"
            color_Brown_Monza_26_10_: "#1aba1a1a"
            color_Brown_Monza_26_5_: "#0dba1a1a"
            color_Brown_Monza_26_80_: "#ccba1a1a"
            color_Gray_Boulder_20: "#757575"
            color_Tan_Vanilla_19_10_: "#1ad9c3ad"
            color_Tan_Vanilla_19_20_: "#33d9c3ad"
            color_Tan_Vanilla_19_30_: "#4dd9c3ad"
            color_White_Alabaster_2: "#f9f9f9"
            color_White_Alabaster_2_90_: "#e5f9f9f9"
            color_White_Gallery_2: "#eeeeee"
            color_White_Mercury_7: "#e2e2e2"
            color_White_White: "#ffffff"
            color_White_Wild_Sand_2: "#f3f3f3"
        }
        numbers: HTML_to_FigmaNumbers {
            blur_radius_12: 12
            fontSize_10: 10
            fontSize_11: 11
            fontSize_13: 13
            fontSize_14: 14
            fontSize_9: 9
            letterSpacing_0_5: 0.5
            letterSpacing_1_1: 1.100000023841858
            letterSpacing_1_2: 1.2000000476837158
            letterSpacing__0_6: -0.6000000238418579
            lineHeight_13_5: 13.5
            lineHeight_15: 15
            lineHeight_16_1: 16
            lineHeight_16_5: 16.5
            lineHeight_19_5: 19.5
            lineHeight_24: 24
            lineHeight_28: 28
            opacity_100: 100
            opacity_45_7089: 45.708900451660156
            opacity_59_69799999999999: 59.698001861572266
            opacity_60: 60
            opacity_70: 70
            opacity_80: 80
            radius_20: 20
            radius_4: 4
            radius_6: 6
            radius_8: 8
            radius_9999: 9999
            shadow_offset_0: 0
            shadow_offset_1: 1
            shadow_offset_25: 25
            shadow_offset_8: -8
            shadow_radius_2: 2
            shadow_radius_32: 32
            shadow_radius_50: 50
            shadow_spread_12: -12
        }
        strings: HTML_to_FigmaStrings {
            fontFamily_Inter: "Inter"
            fontFamily_JetBrains_Mono: "JetBrains Mono"
            fontStyle_Black: "Black"
            fontStyle_Bold: "Bold"
            fontStyle_Medium: "Medium"
            fontStyle_Regular: "Regular"
        }
    }
}