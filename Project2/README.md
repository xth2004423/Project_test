Project2 - 使用说明

简要说明

这是一个简单的 Android 聊天包解析工具（演示/测试用）。

功能

- --test 模式：自动在指定目录生成示例数据并将解析结果以 CSV 输出到 <input>/output/。
- 正常模式：解析指定应用包目录并将解析结果写入指定的 SQLite 数据库（若未指定 --output，会生成默认的 parsed_output.db 或 <file>_parsed.db）。

使用方法

1) 运行测试数据（推荐初次验证）
   - 示例（PowerShell）：
	 & "${PROJECT_DIR}\x64\Debug\Project2.exe" --input "${PROJECT_DIR}\test_0" --test
   - 说明：程序会在 test_0 下生成示例 shared_prefs、databases、files，并把 CSV 输出到 test_0/output/。

2) 解析真实包目录并写入 SQLite
   - 示例：
	 & "${PROJECT_DIR}\x64\Debug\Project2.exe" --input "C:\path\to\app_package_dir" --output "C:\out\result.db"
   - 如果不提供 --output，程序会在输入路径旁边创建 parsed_output.db 或 <file>_parsed.db

文件说明

- main.cpp - 主程序入口
- io.h/.cpp - 简单文件读写工具
- xmlutil.h/.cpp - 简单 XML 字段提取工具
- md5.h/.cpp - 附件 MD5 计算
- sqlite3.h/.c - 本地 stub（用于示例构建）；生产环境建议替换为 SQLite 官方 amalgamation

测试用例

- test_0/ - 用于演示的空目录（或将由 --test 填充生成示例数据）

联系方式

如需修改输出格式（例如全部输出为 CSV）或替换为正式 SQLite，请说明需求。