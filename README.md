# 日语翻译工具 (JP Translator)

基于 Qt6 + DeepSeek API 的日语→简体中文翻译工具，专为游戏文本JSON翻译设计。

## 功能特性

- **DeepSeek API**：调用 DeepSeek Chat API 进行日→中翻译
- **JSON 批量翻译**：支持键值对格式的 JSON 文件，仅翻译值部分
- **智能日语检测**：自动识别假名/汉字，跳过纯英文/数字条目
- **实时显示**：表格实时展示每行翻译进度（原文/译文/状态）
- **批次拆分**：自动拆分为小批次发送，避免单次 token 超限
- **并发控制**：可调节 1-5 个并发 API 请求
- **暂停/继续**：随时暂停，进度自动保存（.progress.json）
- **失败重试**：解析失败或网络超时的条目自动逐条重试
- **补翻译模式**：仅翻译含假名的失败条目（跳过已翻译的中文）
- **翻译记忆库**：自动缓存已翻译文本，相同文本即时命中，节省 API 调用
- **专有名词库**：管理人名/地名等，API 发送前自动替换，防止错翻
- **多模式提示词**：游戏文本 / 通用文本 / 文学剧本 + 自定义模式

## 构建要求

- Qt 6.x (Widgets, Network, Core)
- CMake 3.16+
- C++17 编译器 (MinGW / MSVC / GCC / Clang)

## 构建方法

```bash
mkdir build && cd build
cmake .. -G "MinGW Makefiles"    # Windows/MinGW
cmake ..                         # Linux/macOS
cmake --build .
```

## 使用方法

1. 输入 DeepSeek API 密钥（`sk-...`），点击保存
2. 选择 JSON 翻译文件（格式：`{"key": "日语文本", ...}`）
3. 程序自动验证格式并分析日语条目数量
4. 点击「开始翻译」，实时查看进度
5. 翻译完成后保存结果

## 数据存储

翻译记忆库、专有名词库、模式配置存储在：
- Windows: `%LOCALAPPDATA%\JPTranslator\JP Translator\`
- Linux: `~/.local/share/JPTranslator/JP Translator/`
- macOS: `~/Library/Application Support/JPTranslator/JP Translator/`

## 许可

MIT License
