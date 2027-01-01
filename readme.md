# randomChoser
是在之前版本上的全面升级版，修复了一些功能。当然，也增加了新的功能。   
This is a version updated from the old, with some functions fixed. Also, some new functions added.  

当然，目前没有完成，需要上次的成品的，请移步至gdi+分支。  
However, this solution haven't completed. If you need the last version's source, please change to gdi+ brunch.  

环境：VS 2026 C++23  
environment: VS 2026 C++23  

开发人员可以再度查阅readmeForCode.md【位于documentation文件夹下】。  
The developers could read readmeForCode.md which is in the documentation folder.  
## Windows x64 构建与测试

使用 Visual Studio 2026 的 C++ 桌面开发工具和 Windows SDK。在开发者 PowerShell 中从项目根目录运行以下命令。

```powershell
msbuild randomChoser.slnx /m:1 /p:Platform=x64 /p:Configuration=Release
.\tests\run.cmd
python tests\ui.py x64\Release\randomChoser.exe
```

SQLite 源码目录默认是项目根目录往上两级的 `thirdParty\sqlite-amalgamation-3510100`。可以用 `/p:SQLiteDir=完整目录` 指定包含 `sqlite3.c` 和 `sqlite3.h` 的目录。如果遇到 MSVC 的 LNK1101，可追加 `/p:NoPdb=true` 构建不带调试符号的程序。数据和窗口测试各自使用临时目录，窗口测试需要 Python 3 和可交互的 Windows 桌面。

## 名单和旧数据

程序沿用启动工作目录内的 `database.db`。迁移前先备份该文件，首次运行看不到旧名单时请先检查工作目录。新建名单的标题不能含空白，不能使用 `lists`、`defaultList` 或以 `left`、`last` 结尾。名单内容按空白分隔，同名条目保留各自的抽取次数。

新密码采用带随机盐的 PBKDF2-HMAC-SHA256。旧版明文密码在下次成功修改对应名单时升级，旧版本无法验证升级后的密码。密码仅用于应用内的修改和删除校验，名单内容仍是明文。选择不设密码的名单只读，仍可以确认删除。
