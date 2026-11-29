# 构建与检查

使用 Windows 11 x64、Visual Studio C++ x64 Build Tools 和 Windows SDK（本次构建使用 10.0.26100.0）。在项目目录运行构建脚本。

    pwsh -File .\build.ps1

构建脚本下载并校验 Microsoft.Gaming.XboxGameBar 7.3.2607010，然后生成 C++/WinRT 投影并打包。产物为同级 build 目录下的 ReticleGameBar-x64.msix，可将其与 Install.cmd、install.ps1 放在一起。已缓存的微软 SDK 压缩包可放在 build/sdk.nupkg 供离线构建。应用运行时依赖 Microsoft.VCLibs.140.00 x64。

在 x64 Native Tools Command Prompt 中运行数值和绘制测试。

    cl /nologo /std:c++17 /EHsc /utf-8 model_test.cpp /Fe:model_test.exe
    model_test.exe

本次已验证 C++ 编译、Game Bar 扩展声明、MSIX 包内文件完整性、七种形状、固定窗口移动与尺寸恢复判断、乌鲁鲁橙环的分辨率与 FOV 换算、普通与大招双标、FOV 上限、小数角度、独立微调和 1.1 方案读取。最后交付的版本在 CodexSandboxOffline 账户中构建。Game Bar 固定后的画面及当前游戏版本内的实际落点待交互验证。
