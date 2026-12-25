# 7zFM — 7-Zip File Manager (VS2022 / Win32 / WTL / x64 静态)

本仓库已将 7-Zip 26.06 的 **7-Zip File Manager (7zFM)** 改为单一的 Windows x64 Visual Studio 2022 C++ 项目，使用原生 Win32 控件与 WTL 10，并启用 Windows 10/11 视觉样式（深色标题栏、Mica / Acrylic / Tabbed 背景）。

## 特性

- **VS2022 工程**：`7zFM.sln` + `7zFM.vcxproj`，仅提供 `Debug|x64` 与 `Release|x64`。
- **静态链接**：Release 使用 `/MT`，Debug 使用 `/MTd`；输出 `bin\x64\<Configuration>\7zFM.exe` 可独立运行，不依赖 VC++ 运行库 DLL。
- **vcpkg 依赖管理**：根目录 `vcpkg.json` 声明 `wtl`；本地 overlay port `third_party/vcpkg-ports/wtl` 基于 `third_party/WTL` 提供头文件。
- **原生 Win32 控件**：ListView、TreeView、ComboBox、ToolBar、Edit、PropertySheet 等均为系统原生控件，manifest 启用 Common Controls 6.0、DPI 感知与 longPath 支持。
- **Windows 11 / 10 主题**：
  - Windows 11 22H2+：`DWMWA_SYSTEMBACKDROP_TYPE` 支持 **Mica / Acrylic / Tabbed**。
  - Windows 11 21H2：Mica (`DWMWA_MICA_EFFECT`) 与 Acrylic 兼容路径。
  - Windows 10：Acrylic 使用 `SetWindowCompositionAttribute`。
  - 自动跟随系统深色模式设置深色标题栏，并响应 `WM_SETTINGCHANGE` / `WM_THEMECHANGED` / `WM_DWMCOMPOSITIONCHANGED`。
  - 主窗口与所有顶级对话框（包括属性页窗口）都会应用主题。
- **背景切换**：在 `工具 -> 选项... -> 设置` 的 “Window backdrop” 下拉框，或 `查看 -> Backdrop` 菜单中选择 `None / Mica / Acrylic / Tabbed`。
  - 设置保存在注册表 `HKCU\Software\7-Zip\FM` 的 `Backdrop` 值（DWORD：0=None, 1=Mica, 2=Acrylic, 3=Tabbed）。
- **跨平台资产已移除**：删除了 macOS workflow、GCC/Clang/macOS Makefile 与变量文件、ARM/ARM64 汇编、旧 `.dsp/.dsw`、nmake makefile 等；仅保留 Windows x64 构建所需的 x64 MASM 源文件。

## 环境要求

- Visual Studio 2022（v143 工具集，MSVC x64 + MASM）
- Windows 10 SDK（推荐 10.0.22621 或更新；工程默认使用已安装的最新 10.0 SDK）
- 如需自行管理 vcpkg 依赖，可使用 VS 自带的 vcpkg 或独立 vcpkg

> 若使用更新版本 VS（如 VS 2026 / v145）验证，可在命令行覆盖工具集：
> ```powershell
> msbuild 7zFM.sln /p:Configuration=Release /p:Platform=x64 /p:PlatformToolset=v145 /m
> ```

## 构建

### 直接构建（使用仓库内置的 WTL 头文件）

```powershell
msbuild 7zFM.sln /p:Configuration=Release /p:Platform=x64 /m
```

输出：`bin\x64\Release\7zFM.exe`。

### 通过 vcpkg 安装 WTL 后构建

```powershell
# 安装依赖到 vcpkg_installed\x64-windows-static
vcpkg install --triplet x64-windows-static `
    --x-manifest-root=. `
    --overlay-ports=third_party/vcpkg-ports

msbuild 7zFM.sln /p:Configuration=Release /p:Platform=x64 /m
```

`vcpkg.props` / `vcpkg.targets` 会在设置 `VCPKG_ROOT` 时导入 VS 的 vcpkg MSBuild 集成。为避免离线环境下自动下载工具链，工程默认将 `VcpkgManifestInstall` 设为 `false`；如希望构建时自动执行 manifest 安装，可传入 `/p:VcpkgManifestInstall=true`（或设置 `VcpkgEnableManifest=false` 仅使用本地 WTL 头文件）。

## 工程结构

- `7zFM.sln` / `7zFM.vcxproj`：唯一的构建工程。
- `CPP/7zip/UI/FileManager/Backdrop.h` / `Backdrop.cpp`：Windows 10/11 背景与深色标题栏实现。
- `CPP/7zip/Bundles/Fm/resource.rc`：7zFM 资源入口（含 `7zFM.exe.manifest`）。
- `CPP/7zip/UI/FileManager/7zFM.exe.manifest`：Common Controls 6.0、Windows 10 支持、DPI 与长路径声明。
- `third_party/WTL`：WTL 10 头文件。
- `third_party/vcpkg-ports/wtl`：vcpkg overlay port。
- `vcpkg.json` / `vcpkg-configuration.json`：vcpkg manifest 配置。
- `vcpkg.props` / `vcpkg.targets`：可选的 MSBuild vcpkg 集成入口。

## 许可

7-Zip 遵循 GNU LGPL / BSD / unRAR 等许可；WTL 遵循 MS-PL。详见原始 7-Zip 与 WTL 文档。
