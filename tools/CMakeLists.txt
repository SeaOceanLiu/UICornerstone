# validate_layout -- 声明式 UI JSON 语法校验器（独立子工程，与后端无关）
# 设计：design/JSON_Schema_Design.md（§4.9 归档/协议/产物、§5.3 CMake 集成）
# 构建：cmake -S tools -B build/tools && cmake --build build/tools --config Debug
cmake_minimum_required(VERSION 3.15)
project(validate_layout LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ── PropertyNames.h 头文件注入（决策 4.3/4.9）──
# 主仓 include/PropertyNames.h 构建期拷贝至 generated/，DEPENDS 监视变更自动重拷；
# 拷贝件为构建产物非第二源（不入库），tools 对主仓零路径耦合、可整体拎走。
set(PN_SRC "${CMAKE_CURRENT_SOURCE_DIR}/../include/PropertyNames.h")
set(GEN_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")
file(MAKE_DIRECTORY "${GEN_DIR}")
add_custom_command(
    OUTPUT "${GEN_DIR}/PropertyNames.h"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${PN_SRC}" "${GEN_DIR}/PropertyNames.h"
    DEPENDS "${PN_SRC}"
    COMMENT "[tools] sync PropertyNames.h from main repo")
add_custom_target(sync_property_names DEPENDS "${GEN_DIR}/PropertyNames.h")

# CR20261228001：共享纯校验单元（构建期拷贝至 generated/，tools 保持独立可拎走）
set(CV_SRC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../src")
add_custom_command(
    OUTPUT "${GEN_DIR}/ComponentValidation.h"
           "${GEN_DIR}/ComponentValidation.cpp"
           "${GEN_DIR}/UnicodeNameTable.h"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CV_SRC_DIR}/ComponentValidation.h" "${GEN_DIR}/ComponentValidation.h"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CV_SRC_DIR}/ComponentValidation.cpp" "${GEN_DIR}/ComponentValidation.cpp"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CV_SRC_DIR}/UnicodeNameTable.h" "${GEN_DIR}/UnicodeNameTable.h"
    DEPENDS "${CV_SRC_DIR}/ComponentValidation.h"
            "${CV_SRC_DIR}/ComponentValidation.cpp"
            "${CV_SRC_DIR}/UnicodeNameTable.h"
    COMMENT "[tools] sync ComponentValidation/UnicodeNameTable from main repo")
add_custom_target(sync_component_validation DEPENDS
    "${GEN_DIR}/ComponentValidation.h"
    "${GEN_DIR}/ComponentValidation.cpp"
    "${GEN_DIR}/UnicodeNameTable.h")

add_executable(validate_layout
    validate_layout.cpp
    LayoutValidator.cpp
    "${GEN_DIR}/ComponentValidation.cpp")
add_dependencies(validate_layout sync_property_names sync_component_validation)
add_custom_command(TARGET validate_layout POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/../docs/schema/part-types.json"
        "$<TARGET_FILE_DIR:validate_layout>/part-types.json")
target_include_directories(validate_layout PRIVATE
    "${GEN_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/../subModules/json/single_include")

if(WIN32)
    target_compile_options(validate_layout PRIVATE /W4 /utf-8)
else()
    target_compile_options(validate_layout PRIVATE -Wall -Wextra)
endif()

# ── ctest 自包含注册（与三棵 UI 后端树零耦合）──
file(GLOB LAYOUT_SAMPLES "${CMAKE_CURRENT_SOURCE_DIR}/../layouts/*.json")
enable_testing()
# ① Schema 合法性自检：对 schema 文件本身跑 validateSchema（引用幽灵键 → 退出码 2）
add_test(NAME schema_selfcheck
    COMMAND validate_layout --schema-only
        "--schema=${CMAKE_CURRENT_SOURCE_DIR}/../docs/schema/declarative-ui.schema.json"
        "--property-names=${GEN_DIR}/PropertyNames.h")
# ② 样本回归：layouts/ 全部样本 --strict 断言退出码 0（WORKING_DIRECTORY 使相对路径生效）
add_test(NAME layouts_strict
    COMMAND validate_layout --strict
        "--schema=${CMAKE_CURRENT_SOURCE_DIR}/../docs/schema/declarative-ui.schema.json"
        "--property-names=${GEN_DIR}/PropertyNames.h"
        ${LAYOUT_SAMPLES})
set_tests_properties(layouts_strict PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/..")

# ③ 负例回归：坏布局必须被抓（validate_layout 退出码非 0 → WILL_FAIL 反转为通过）
add_test(NAME cr_embedded_scrollbar_good
    COMMAND validate_layout --strict
        "--schema=${CMAKE_CURRENT_SOURCE_DIR}/../docs/schema/declarative-ui.schema.json"
        "--property-names=${GEN_DIR}/PropertyNames.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/cr_embedded_scrollbar_good.json")
set(BAD_SCROLLBAR_LAYOUTS
    bad_host_scrollbar_thickness.json
    bad_part_scrollbar_thickness.json
    bad_hscrollbar_thickness.json
    bad_part_scrollbar_fields.json)
foreach(bad ${BAD_SCROLLBAR_LAYOUTS})
    add_test(NAME "negative_${bad}"
        COMMAND validate_layout --strict
            "--schema=${CMAKE_CURRENT_SOURCE_DIR}/../docs/schema/declarative-ui.schema.json"
            "--property-names=${GEN_DIR}/PropertyNames.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/${bad}")
    set_tests_properties("negative_${bad}" PROPERTIES WILL_FAIL TRUE)
endforeach()
set(BAD_LAYOUTS
    bad_missing_type.json   # 缺 type
    bad_unknown_key.json    # 全局/控件级未知键
    bad_enum.json           # 枚举非法
    bad_color.json          # 颜色非 hex（"red"）
    bad_typemismatch.json   # size 应 integer 实际 string
    bad_colorformat.json    # #12345 位数不足
    bad_embedded_field.json # CR20261203005：title-label 未列入允许集合的字段
    bad_embedded_font_bogus.json
    bad_embedded_shadow_bogus.json
    bad_embedded_shadow_enabled.json
    bad_embedded_shadow_color.json
    bad_embedded_shadow_offset_type.json
    bad_embedded_shadow_blur_range.json
    bad_embedded_caption_font_bogus.json
    bad_component_part_nested.json
    bad_component_part_type_mismatch.json
    bad_component_part_schema_unsupported.json
    bad_component_part_property_map.json
    bad_nested_part_undeclared.json
    bad_nested_leaf_field.json
    bad_nested_leaf_parts.json
    bad_nested_include.json
    bad_nested_template_default.json
    bad_nested_type_mismatch.json
    bad_nested_cycle.json
    bad_nested_depth.json
    bad_context_menu_id_type.json
    bad_tab_trailing_control_type.json
    bad_tab_indicator_legacy_key.json
    bad_code_editor_word_wrap.json
    bad_code_editor_negative_gutter.json
    bad_code_editor_placeholder.json
    bad_code_editor_bad_color.json
    bad_text_tab_width_range.json
    bad_code_editor_tab_width_zero.json
    bad_text_tab_indent_type.json
    bad_text_tab_width_float.json
    bad_code_editor_tab_width_string.json)
add_test(NAME text_tab_indent_ok
    COMMAND validate_layout --strict
        "--schema=${CMAKE_CURRENT_SOURCE_DIR}/../docs/schema/declarative-ui.schema.json"
        "--property-names=${GEN_DIR}/PropertyNames.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/cr_text_tab_indent_ok.json")
foreach(bad ${BAD_LAYOUTS})
    add_test(NAME "negative_${bad}"
        COMMAND validate_layout --strict
            "--schema=${CMAKE_CURRENT_SOURCE_DIR}/../docs/schema/declarative-ui.schema.json"
            "--property-names=${GEN_DIR}/PropertyNames.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/${bad}")
    set_tests_properties("negative_${bad}" PROPERTIES WILL_FAIL TRUE)
endforeach()
# 幽灵键 Schema → 退出码 2（--schema-only）
add_test(NAME negative_schema_ghost_key
    COMMAND validate_layout --schema-only
        "--schema=${CMAKE_CURRENT_SOURCE_DIR}/tests/bad_schema_ref.json"
        "--property-names=${GEN_DIR}/PropertyNames.h")
set_tests_properties(negative_schema_ghost_key PROPERTIES WILL_FAIL TRUE)

# ── CR20261203005：object 型 part 字段 rect（合成 schema，验证通用对象规则）──
add_test(NAME embedded_rect_valid
    COMMAND validate_layout --strict
        "--schema=${CMAKE_CURRENT_SOURCE_DIR}/tests/embedded_rect_schema.json"
        "--property-names=${GEN_DIR}/PropertyNames.h"
        "--part-types=${CMAKE_CURRENT_SOURCE_DIR}/tests/embedded_part_types_min.json"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/embedded_rect_good.json")
add_test(NAME embedded_rect_invalid
    COMMAND validate_layout --strict
        "--schema=${CMAKE_CURRENT_SOURCE_DIR}/tests/embedded_rect_schema.json"
        "--property-names=${GEN_DIR}/PropertyNames.h"
        "--part-types=${CMAKE_CURRENT_SOURCE_DIR}/tests/embedded_part_types_min.json"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/embedded_rect_bad.json")
set_tests_properties(embedded_rect_invalid PROPERTIES WILL_FAIL TRUE)
add_test(NAME embedded_rect_leaf_exclude
    COMMAND validate_layout --strict
        "--schema=${CMAKE_CURRENT_SOURCE_DIR}/tests/embedded_rect_exclude_schema.json"
        "--property-names=${GEN_DIR}/PropertyNames.h"
        "--part-types=${CMAKE_CURRENT_SOURCE_DIR}/tests/embedded_part_types_min.json"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/embedded_rect_exclude_bad.json")
set_tests_properties(embedded_rect_leaf_exclude PROPERTIES WILL_FAIL TRUE)

# ── CR20261214002：box-shadow 对象逐字段 allowlist ──
add_test(NAME embedded_box_shadow_good
    COMMAND validate_layout --strict
        "--schema=${CMAKE_CURRENT_SOURCE_DIR}/../docs/schema/declarative-ui.schema.json"
        "--property-names=${GEN_DIR}/PropertyNames.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/embedded_box_shadow_good.json")
add_test(NAME embedded_box_shadow_unknown
    COMMAND validate_layout --strict
        "--schema=${CMAKE_CURRENT_SOURCE_DIR}/../docs/schema/declarative-ui.schema.json"
        "--property-names=${GEN_DIR}/PropertyNames.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/bad_embedded_box_shadow_unknown.json")
set_tests_properties(embedded_box_shadow_unknown PROPERTIES WILL_FAIL TRUE)
add_test(NAME embedded_box_shadow_color
    COMMAND validate_layout --strict
        "--schema=${CMAKE_CURRENT_SOURCE_DIR}/../docs/schema/declarative-ui.schema.json"
        "--property-names=${GEN_DIR}/PropertyNames.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/bad_embedded_box_shadow_color.json")
set_tests_properties(embedded_box_shadow_color PROPERTIES WILL_FAIL TRUE)

# ── CR20261214003/14004：$root / Panel part 与注册表 ──
add_test(NAME root_id_compat
    COMMAND validate_layout --strict
        "--schema=${CMAKE_CURRENT_SOURCE_DIR}/../docs/schema/declarative-ui.schema.json"
        "--property-names=${GEN_DIR}/PropertyNames.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/root_id_compat.json")
set(BAD_ROOT_PANEL
    bad_root_part_value_parts.json
    bad_root_part_schema.json
    bad_root_template_not_panel.json
    bad_component_template_non_panel.json
    bad_panel_non_direct.json
    bad_root_direct_child_id.json
    bad_root_part_name.json
    bad_panel_field_font.json)
foreach(bad ${BAD_ROOT_PANEL})
    add_test(NAME "negative_${bad}"
        COMMAND validate_layout --strict
            "--schema=${CMAKE_CURRENT_SOURCE_DIR}/../docs/schema/declarative-ui.schema.json"
            "--property-names=${GEN_DIR}/PropertyNames.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/${bad}")
    set_tests_properties("negative_${bad}" PROPERTIES WILL_FAIL TRUE)
endforeach()

# ── CR20261215001/15002：叶 part 类型扩展/Button alignment ──
add_test(NAME slider_track_object_good
    COMMAND validate_layout --strict
        "--schema=${CMAKE_CURRENT_SOURCE_DIR}/../docs/schema/declarative-ui.schema.json"
        "--property-names=${GEN_DIR}/PropertyNames.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/slider_track_object_good.json")
set(BAD_PART_TYPE_EXPANSION
    bad_part_checked_state.json
    bad_part_password_char.json
    bad_part_alignment.json
    bad_part_alignment_number.json
    bad_part_alignment_null.json
    bad_part_image_both.json
    bad_part_colors_include.json
    bad_part_include_unknown.json
    bad_part_colors_input_text_hover.json
    bad_part_colors_3full_pressed.json
    bad_part_type_0_check-box.json
    bad_part_type_1_edit-box.json
    bad_part_type_2_image.json
    bad_part_type_3_animation.json
    bad_part_type_4_shape.json
    bad_part_type_5_slider.json
    bad_part_type_6_numeric-up-down.json
    bad_part_type_7_combo-box.json
    bad_part_type_8_text-area.json
    bad_part_type_9_progress-bar.json
    bad_part_type_10_color-picker.json)
foreach(bad ${BAD_PART_TYPE_EXPANSION})
    add_test(NAME "negative_${bad}"
        COMMAND validate_layout --strict
            "--schema=${CMAKE_CURRENT_SOURCE_DIR}/../docs/schema/declarative-ui.schema.json"
            "--property-names=${GEN_DIR}/PropertyNames.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/${bad}")
    set_tests_properties("negative_${bad}" PROPERTIES WILL_FAIL TRUE)
endforeach()
