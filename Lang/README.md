# 7-Zip File Manager 语言资源目录

此目录用于存放 7-Zip 官方多语言资源文件（`.txt`），供 7zFM 运行时加载。

## 语言文件来源

7-Zip 官方语言文件托管在 GitHub：
https://github.com/ip7z/7zip/tree/master/CPP/lang

每个语言文件命名为 `<语言代码>.txt`（例如 `english.txt`, `russian.txt`, `chinese.txt` 等）。

## 运行时加载路径

7zFM 启动时会从模块目录（即 `7zFM.exe` 所在目录）的 `Lang\` 子目录加载语言文件：

```
7zFM.exe
Lang\
  english.txt
  russian.txt
  chinese.txt
  ...
```

## 构建时部署

- **本地构建**：将需要的 `.txt` 语言文件复制到本 `Lang/` 目录，构建时会自动复制到输出目录的 `Lang\` 子目录。
- **GitHub Actions**：构建工作流会自动从 `ip7z/7zip` 仓库的 `CPP/lang/` 下载全部官方语言文件，并部署到输出目录的 `Lang\` 子目录。

## 已支持的语言代码

参见 `CPP/7zip/UI/FileManager/LangUtils.cpp` 中的 `kLangs` 字符串列表。
