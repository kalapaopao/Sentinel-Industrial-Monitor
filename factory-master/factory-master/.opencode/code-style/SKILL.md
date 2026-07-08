---
name: code-style
description: Use when writing or editing C++ code. Enforces the vision-hero RoboMaster project's coding conventions.
---

## Naming

| Category | Convention | Examples |
|----------|-----------|---------|
| Class / Struct | PascalCase | `ArmorProcessor`, `ArmorsData`, `GyroFrame` |
| Function | snake_case | `armors_function`, `set_center`, `read_camera` |
| Variable | snake_case | `cfg`, `target`, `armors_list` |
| Private member | trailing `_` | `detector_cfg_`, `windowName_`, `running_` |
| Constant / constexpr | UPPER_SNAKE_CASE | `INPUT_W`, `OUTPUT_ELEMENTS`, `MAX_QUEUE_SIZE` |
| Enum class | PascalCase; values snake_case | `ArmorType::big`, `TrackerState::lost` |
| Namespace | snake_case | `rm_auto_aim`, `tools` |

## Formatting

- Indent: **4 spaces**, no tabs
- `public:` / `private:` at same indent as enclosing class
- `{` on same line for: `namespace`, `class`, `struct`, `enum`, `if`, `for`, `while`, `switch`
- Constructor initializer list: colon on constructor line, items indented +4 on subsequent lines
- Space before `(` in keywords: `if (`, `for (`, `while (`, `switch (`
- No space before `(` in function calls: `func(arg)`

## Headers & Includes

- File header:
  ```cpp
  /*
   * SPDX-FileCopyrightText: 2026 buzheng
   * SPDX-License-Identifier: AGPL-3.0-only
   * Full license see root LICENSE file
   */
  ```
- Include guard: `#pragma once` (do NOT use `#ifndef`)
- No blank line between `#pragma once` and first `#include`

## Interface Design

- One public method per entry point. 每个模块对外暴露 1-2 个核心方法
- Internal helpers stay private (如 `set_center_*`、`calculate_*` 放在 private 区)
- Constructor takes a config struct, not a parameter list
- Return simple value types; avoid out-parameters or raw pointers
- `explicit` on single-argument constructors
- Method names describe *what*, not *how*: `read_camera()` ✓

## Other

- Pointers/references attached to type: `cv::Mat& img`, `const std::string&`
- Minimize comments; when used, explain *why* not *what*
- Namespace closing with comment: `} // namespace rm_auto_aim`
