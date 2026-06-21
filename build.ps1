<# 
.SYNOPSIS
    WindyPics 自动构建脚本
.DESCRIPTION
    自动定位 Qt6 安装路径，运行 CMake 配置和构建。
    生成 compile_commands.json 供 VSCode IntelliSense 使用。
.PARAMETER Action
    build (默认) - 配置并编译项目
    clean         - 清理 build 目录后重新构建
    configure     - 仅运行 CMake 配置，不编译
    rebuild       - 清理后完全重建
.EXAMPLE
    .\build.ps1              # 默认构建
    .\build.ps1 clean        # 清理后构建
    .\build.ps1 configure    # 仅配置
    .\build.ps1 rebuild      # 完全重建
    .\build.ps1 run           # 构建并启动程序
#>

param(
    [ValidateSet("build", "clean", "configure", "rebuild", "run")]
    [string]$Action = "build"
)

$ErrorActionPreference = "Stop"
$ScriptDir  = Split-Path -Parent $MyInvocation.MyCommand.Path
$ProjectRoot = $ScriptDir
$BuildDir   = Join-Path $ScriptDir "build"

# ═══════════════════════════════════════════════════════
#  终端颜色定义
# ═══════════════════════════════════════════════════════
function Write-Info    { Write-Host "[INFO]    $args" -ForegroundColor Cyan }
function Write-Success { Write-Host "[SUCCESS] $args" -ForegroundColor Green }
function Write-Warn    { Write-Host "[WARNING] $args" -ForegroundColor Yellow }
function Write-ErrorMsg { Write-Host "[ERROR]   $args" -ForegroundColor Red }

# ═══════════════════════════════════════════════════════
#  Qt6 自动检测
# ═══════════════════════════════════════════════════════
function Find-Qt6Prefix {
    Write-Info "正在检测 Qt6 安装路径..."
    $qtPrefix = $null

    # ── 策略 1：环境变量 Qt6_DIR ──────────────────────
    if ($env:Qt6_DIR) {
        $candidate = $env:Qt6_DIR
        if (Test-Path (Join-Path $candidate "bin\qmake.exe")) {
            $qtPrefix = $candidate
            Write-Success "通过环境变量 Qt6_DIR 找到: $qtPrefix"
            return $qtPrefix
        }
        if (Test-Path (Join-Path $candidate "lib\cmake\Qt6")) {
            $qtPrefix = $candidate
            Write-Success "通过环境变量 Qt6_DIR (CMake 布局) 找到: $qtPrefix"
            return $qtPrefix
        }
        Write-Warn "环境变量 Qt6_DIR 指向 '$candidate'，但未找到有效 Qt 安装"
    }

    # ── 策略 2：PATH 中查找 qmake ──────────────────────
    $qmakeCandidates = @()
    foreach ($cmd in @("qmake6.exe", "qmake.exe")) {
        $found = Get-Command $cmd -ErrorAction SilentlyContinue
        if ($found) {
            $qmakeCandidates += $found.Source
        }
    }

    foreach ($qmakePath in $qmakeCandidates) {
        try {
            $qtInfo = & $qmakePath -query QT_INSTALL_PREFIX 2>&1
            $candidate = $qtInfo.Trim()
            if ($candidate -and (Test-Path (Join-Path $candidate "bin\qmake.exe"))) {
                # 验证 Qt 版本 >= 6
                $verOutput = & $qmakePath -query QT_VERSION 2>&1
                if ($verOutput.Trim() -match "^6\.") {
                    $qtPrefix = $candidate
                    Write-Success "通过 PATH 中 qmake 找到: $qtPrefix (v$($verOutput.Trim()))"
                    return $qtPrefix
                } else {
                    Write-Warn "找到 qmake 但版本为 $($verOutput.Trim())，需要 Qt 6.x"
                }
            }
        } catch {
            Write-Warn "qmake 查询失败: $qmakePath"
        }
    }

    # ── 策略 3：扫描常见安装目录 ──────────────────────
    $searchRoots = @(
        "C:\Qt"
        "$env:USERPROFILE\Qt"
        "D:\Qt"
        "C:\Program Files\Qt"
    )

    $bestVersion = [version]"0.0"
    $bestPath = $null

    foreach ($root in $searchRoots) {
        if (-not (Test-Path $root)) { continue }

        # 扫描 6.xxx 目录
        $qt6Dirs = Get-ChildItem -Path $root -Directory -ErrorAction SilentlyContinue |
                   Where-Object { $_.Name -match "^6\.\d" } |
                   Sort-Object Name -Descending

        foreach ($verDir in $qt6Dirs) {
            # 扫描编译器子目录 (mingw_64, msvc2022_64, 等)
            $compilerDirs = Get-ChildItem -Path $verDir.FullName -Directory -ErrorAction SilentlyContinue |
                            Where-Object { $_.Name -match "mingw|msvc|win64|clang" } |
                            Sort-Object Name

            foreach ($compDir in $compilerDirs) {
                if (Test-Path (Join-Path $compDir.FullName "bin\qmake.exe")) {
                    # 验证 Qt 版本
                    try {
                        $verStr = & (Join-Path $compDir.FullName "bin\qmake.exe") -query QT_VERSION 2>&1
                        $verStr = $verStr.Trim()
                        if ($verStr -match "^6\.\d") {
                            $thisVer = [version]$verStr
                            if ($thisVer -gt $bestVersion) {
                                $bestVersion = $thisVer
                                $bestPath = $compDir.FullName
                            }
                        }
                    } catch { }
                }
            }
        }
    }

    if ($bestPath) {
        $qtPrefix = $bestPath
        Write-Success "通过目录扫描找到: $qtPrefix (v$bestVersion)"
        return $qtPrefix
    }

    Write-ErrorMsg "未找到 Qt6 安装！请设置环境变量 Qt6_DIR 指向 Qt6 根目录"
    Write-Info "例如: `$env:Qt6_DIR = 'C:\Qt\6.8.3\mingw_64'"
    return $null
}

# ═══════════════════════════════════════════════════════
#  构建工具检测（根据 Qt 编译类型智能匹配生成器）
# ═══════════════════════════════════════════════════════
function Find-BuildGenerator {
    param([string]$QtPrefix)

    # ── 从 Qt 路径推断编译器类型 ────────────────────────
    $qtCompilerType = "unknown"
    if ($QtPrefix -match "mingw") {
        $qtCompilerType = "mingw"
    } elseif ($QtPrefix -match "msvc") {
        $qtCompilerType = "msvc"
    } elseif ($QtPrefix -match "clang") {
        $qtCompilerType = "clang"
    }

    Write-Info "Qt 编译器类型: $qtCompilerType"

    # ── MinGW Qt → 强制使用 Qt 自带的 MinGW ────────────
    if ($qtCompilerType -eq "mingw") {
        $possible = @(
            "C:\Qt\Tools\mingw1310_64\bin\mingw32-make.exe",
            "C:\Qt\Tools\mingw1120_64\bin\mingw32-make.exe",
            "C:\Qt\Tools\mingw810_64\bin\mingw32-make.exe"
        )
        foreach ($p in $possible) {
            if (Test-Path $p) {
                Write-Info "使用 MinGW Makefiles: $p"
                return @{ Generator = "MinGW Makefiles"; MakeProgram = $p; CompilerType = "mingw" }
            }
        }
        # 回退 PATH 中的 mingw32-make（可能不兼容）
        $mingwMake = Get-Command "mingw32-make.exe" -ErrorAction SilentlyContinue
        if ($mingwMake) {
            Write-Warn "未找到 Qt 自带 MinGW，回退到 PATH: $($mingwMake.Source)"
            return @{ Generator = "MinGW Makefiles"; MakeProgram = $mingwMake.Source; CompilerType = "mingw" }
        }
    }

    # ── MSVC Qt → 优先 Visual Studio ───────────────────
    if ($qtCompilerType -eq "msvc") {
        $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
        if (Test-Path $vswhere) {
            $vsPath = & $vswhere -latest -products * -property installationPath 2>&1
            if ($vsPath) {
                Write-Info "检测到 Visual Studio: $vsPath"
                return @{ Generator = "Visual Studio 17 2022"; MakeProgram = $null }
            }
        }
    }

    # ── 兜底：Ninja（通用） ─────────────────────────────
    $ninja = Get-Command "ninja.exe" -ErrorAction SilentlyContinue
    if ($ninja) {
        Write-Info "使用 Ninja: $($ninja.Source)"
        return @{ Generator = "Ninja"; MakeProgram = $null }
    }

    # ── 最后兜底：MinGW ─────────────────────────────────
    $mingwMake = Get-Command "mingw32-make.exe" -ErrorAction SilentlyContinue
    if ($mingwMake) {
        Write-Info "使用 MinGW Makefiles (兜底): $($mingwMake.Source)"
        return @{ Generator = "MinGW Makefiles"; MakeProgram = $mingwMake.Source; CompilerType = "mingw" }
    }

    Write-Info "使用 CMake 默认生成器"
    return @{ Generator = $null; MakeProgram = $null }
}

# ═══════════════════════════════════════════════════════
#  清理操作
# ═══════════════════════════════════════════════════════
function Invoke-Clean {
    if (Test-Path $BuildDir) {
        Write-Info "正在清理构建目录: $BuildDir"
        Remove-Item -Recurse -Force $BuildDir
        Write-Success "清理完成"
    } else {
        Write-Info "构建目录不存在，无需清理"
    }
}

# ═══════════════════════════════════════════════════════
#  CMake 配置
# ═══════════════════════════════════════════════════════
function Invoke-Configure {
    param(
        [string]$QtPrefix,
        [hashtable]$GeneratorInfo,
        [string]$CompilerType
    )

    # 查找 cmake
    $cmake = Get-Command "cmake.exe" -ErrorAction SilentlyContinue
    if (-not $cmake) {
        # 尝试 Qt 自带的 CMake
        $qtCmake = Join-Path $QtPrefix "bin\cmake.exe"
        if (Test-Path $qtCmake) {
            $cmake = @{ Source = $qtCmake }
        } else {
            # 尝试常用位置
            $cmakeCandidates = @(
                "C:\Qt\Tools\CMake_64\bin\cmake.exe",
                "C:\Program Files\CMake\bin\cmake.exe",
                "${env:ProgramFiles}\CMake\bin\cmake.exe"
            )
            foreach ($cand in $cmakeCandidates) {
                if (Test-Path $cand) {
                    $cmake = @{ Source = $cand }
                    break
                }
            }
        }
    }

    if (-not $cmake) {
        throw "未找到 cmake.exe！请安装 CMake (https://cmake.org) 并添加到 PATH"
    }

    Write-Info "CMake: $($cmake.Source)"
    Write-Info "Qt6 Prefix: $QtPrefix"
    Write-Info "Build Dir: $BuildDir"

    # ── 检查缓存生成器是否匹配，不匹配则自动清理 ──────────
    $cacheFile = Join-Path $BuildDir "CMakeCache.txt"
    if ((Test-Path $cacheFile) -and $GeneratorInfo.Generator) {
        $cachedGen = Get-Content $cacheFile -ErrorAction SilentlyContinue |
                      Select-String "CMAKE_GENERATOR:INTERNAL=(.+)" |
                      ForEach-Object { $_.Matches.Groups[1].Value }
        if ($cachedGen -and $cachedGen -ne $GeneratorInfo.Generator) {
            Write-Warn "CMake 缓存生成器 ($cachedGen) 与当前 ($($GeneratorInfo.Generator)) 不匹配，自动清理..."
            Invoke-Clean
        }
    }

    # 构建 CMake 参数
    $cmakeArgs = @("-S", $ScriptDir, "-B", $BuildDir)

    if ($GeneratorInfo.Generator) {
        $cmakeArgs += @("-G", $GeneratorInfo.Generator)
    }
    if ($GeneratorInfo.MakeProgram) {
        $cmakeArgs += @("-DCMAKE_MAKE_PROGRAM=$($GeneratorInfo.MakeProgram)")
    }

    $cmakeArgs += @(
        "-DCMAKE_PREFIX_PATH=$QtPrefix",
        "-DCMAKE_BUILD_TYPE=Release",
        "-DCMAKE_EXPORT_COMPILE_COMMANDS=ON"
    )

    # MinGW 模式下显式指定编译器（避免错用 llvm-mingw 的 clang）
    if ($CompilerType -eq "mingw" -and $GeneratorInfo.MakeProgram) {
        $mingwBin = Split-Path -Parent $GeneratorInfo.MakeProgram
        $gcc = Join-Path $mingwBin "gcc.exe"
        $gxx = Join-Path $mingwBin "g++.exe"
        if ((Test-Path $gcc) -and (Test-Path $gxx)) {
            $cmakeArgs += @(
                "-DCMAKE_C_COMPILER=$gcc",
                "-DCMAKE_CXX_COMPILER=$gxx"
            )
        }
    }

    Write-Info "运行 CMake 配置..."
    Write-Host "  > cmake $($cmakeArgs -join ' ')" -ForegroundColor DarkGray

    & $cmake.Source @cmakeArgs 2>&1 | ForEach-Object {
        if ($_ -match "error|Error|CMake Error") {
            Write-Host "  $_" -ForegroundColor Red
        } elseif ($_ -match "warning|Warning|CMake Warning") {
            Write-Host "  $_" -ForegroundColor Yellow
        } else {
            Write-Host "  $_" -ForegroundColor DarkGray
        }
    }

    if ($LASTEXITCODE -ne 0) {
        throw "CMake 配置失败！"
    }

    Write-Success "CMake 配置完成"

    # 验证 compile_commands.json 是否生成
    $compileCommands = Join-Path $BuildDir "compile_commands.json"
    if (Test-Path $compileCommands) {
        Write-Success "compile_commands.json 已生成: $compileCommands"
    } else {
        Write-Warn "compile_commands.json 未找到，VSCode IntelliSense 可能无法正常工作"
    }
}

# ═══════════════════════════════════════════════════════
#  构建执行
# ═══════════════════════════════════════════════════════
function Invoke-Build {
    $cmake = Get-Command "cmake.exe" -ErrorAction SilentlyContinue
    if (-not $cmake) {
        $cmake = @{ Source = "C:\Qt\Tools\CMake_64\bin\cmake.exe" }
    }

    Write-Info "开始编译 WindyPics..."
    $startTime = Get-Date

    & $cmake.Source --build $BuildDir --config Release --parallel 2>&1 | ForEach-Object {
        if ($_ -match "error|Error|fatal") {
            Write-Host "  $_" -ForegroundColor Red
        } elseif ($_ -match "warning|Warning") {
            Write-Host "  $_" -ForegroundColor Yellow
        } else {
            Write-Host "  $_" -ForegroundColor DarkGray
        }
    }

    if ($LASTEXITCODE -ne 0) {
        throw "编译失败！"
    }

    $endTime = Get-Date
    $duration = ($endTime - $startTime).TotalSeconds.ToString("0.0")
    Write-Success "编译成功！耗时: ${duration}s"

    # 查找输出的可执行文件
    $exePaths = @(
        (Join-Path $BuildDir "WindyPics.exe"),
        (Join-Path $BuildDir "Release\WindyPics.exe"),
        (Join-Path $BuildDir "bin\WindyPics.exe")
    )
    foreach ($p in $exePaths) {
        if (Test-Path $p) {
            Write-Success "可执行文件: $p"
            $script:ExePath = $p
            break
        }
    }
}

# ═══════════════════════════════════════════════════════
#  生成精简发布目录（dist/WindyPics）
# ═══════════════════════════════════════════════════════
function Invoke-Deploy {
    if (-not $script:ExePath -or -not (Test-Path $script:ExePath)) {
        Write-Warn "无可执行文件，跳过部署"
        return
    }

    $windeployqt = Join-Path $script:QtPrefix "bin\windeployqt.exe"
    if (-not (Test-Path $windeployqt)) {
        Write-Warn "未找到 windeployqt.exe，跳过 DLL 部署"
        Write-Info "  手动运行: windeployqt $($script:ExePath)"
        return
    }

    # 发布目标目录
    $DistDir = Join-Path $ProjectRoot "dist\WindyPics"

    # 清理旧发布
    if (Test-Path $DistDir) {
        Write-Info "清理旧的发布目录..."
        Remove-Item -Recurse -Force $DistDir
    }
    New-Item -ItemType Directory -Force -Path $DistDir | Out-Null

    # 复制 exe 到发布目录
    $distExe = Join-Path $DistDir "WindyPics.exe"
    Copy-Item $script:ExePath $distExe -Force

    Write-Info "正在部署 Qt 运行库到发布目录..."
    & $windeployqt $distExe `
        --release `
        --no-translations `
        --no-system-d3d-compiler `
        --dir $DistDir 2>&1 | ForEach-Object {
            if ($_ -match "Updating|Creating|Adding") {
                Write-Host "  $_" -ForegroundColor DarkGray
            } elseif ($_ -match "Warning") {
                Write-Host "  $_" -ForegroundColor Yellow
            } else {
                Write-Host "  $_" -ForegroundColor DarkGray
            }
        }

    # 清理 windeployqt 遗留的无用文件
    $junkPatterns = @("*.ilk", "*.pdb", "*.exp", "*.lib", "vc_redist.*")
    foreach ($pattern in $junkPatterns) {
        Get-ChildItem $DistDir -Filter $pattern -ErrorAction SilentlyContinue | Remove-Item -Force
    }

    if ($LASTEXITCODE -eq 0) {
        $fileCount = (Get-ChildItem $DistDir -Recurse -File | Measure-Object).Count
        Write-Success "发布完成 — dist/WindyPics/ ($fileCount 个文件，可直接分发)"
    } else {
        Write-Warn "windeployqt 返回非零退出码，部分 DLL 可能缺失"
    }

    # 同时部署 DLL 到构建目录（方便开发调试时直接运行 build/WindyPics.exe）
    Write-Info "同步 DLL 到构建目录..."
    $buildExeDir = Split-Path -Parent $script:ExePath
    & $windeployqt $script:ExePath `
        --release `
        --no-translations `
        --no-system-d3d-compiler `
        --dir $buildExeDir 2>&1 | Out-Null

    if ($LASTEXITCODE -eq 0) {
        Write-Success "构建目录 DLL 同步完成"
    }
}

# ═══════════════════════════════════════════════════════
#  启动程序（从发布目录运行）
# ═══════════════════════════════════════════════════════
function Invoke-Run {
    $DistDir = Join-Path $ProjectRoot "dist\WindyPics"
    $distExe = Join-Path $DistDir "WindyPics.exe"

    if (-not (Test-Path $distExe)) {
        throw "发布目录中未找到 WindyPics.exe，请先成功构建"
    }

    Write-Info "启动 WindyPics..."
    Write-Host "  > $distExe" -ForegroundColor DarkGray

    # 启动进程（不等待，不阻塞终端）
    Start-Process -FilePath $distExe -WorkingDirectory $DistDir
    Write-Success "WindyPics 已启动"
}

# ═══════════════════════════════════════════════════════
#  主流程
# ═══════════════════════════════════════════════════════
function Main {
    Write-Host ""
    Write-Host "════════════════════════════════════════════════" -ForegroundColor Cyan
    Write-Host "  WindyPics Build Script v1.0" -ForegroundColor Cyan
    Write-Host "  Action: $Action" -ForegroundColor Cyan
    Write-Host "════════════════════════════════════════════════" -ForegroundColor Cyan
    Write-Host ""

    try {
        # ── 清理 ──────────────────────────────────────
        if ($Action -in @("clean", "rebuild")) {
            Invoke-Clean
        }

        if ($Action -eq "clean") {
            $Action = "build"
        }

        # ── 检测 Qt6 ──────────────────────────────────
        $qtPrefix = Find-Qt6Prefix
        $script:QtPrefix = $qtPrefix
        if (-not $qtPrefix) {
            Write-Host ""
            Write-ErrorMsg "========================================="
            Write-ErrorMsg "  无法继续：未找到 Qt6 安装路径！"
            Write-ErrorMsg "========================================="
            Write-Host ""
            Write-Info "请使用以下方法之一指定 Qt6 路径："
            Write-Info "  1. 设置环境变量: `$env:Qt6_DIR = 'C:\Qt\6.x.x\mingw_64'"
            Write-Info "  2. 将 Qt6 的 bin 目录添加到系统 PATH"
            Write-Info "  3. 安装 Qt6 到默认目录 C:\Qt\6.x.x\"
            Write-Host ""
            exit 1
        }

        # ── 检测构建生成器 ────────────────────────────
        $genInfo = Find-BuildGenerator -QtPrefix $qtPrefix
        if (-not $genInfo.Generator) {
            Write-Warn "使用 CMake 默认生成器"
        }

        # ── CMake 配置 ────────────────────────────────
        Invoke-Configure -QtPrefix $qtPrefix -GeneratorInfo $genInfo -CompilerType $genInfo.CompilerType

        # ── 构建 ───────────────────────────────────────
        if ($Action -in @("build", "rebuild", "run")) {
            Invoke-Build
            Invoke-Deploy
        }

        # ── 运行 ───────────────────────────────────────
        if ($Action -eq "run") {
            Invoke-Run
        }

        Write-Host ""
        Write-Success "========================================="
        Write-Success "  WindyPics - 操作成功完成！"
        Write-Success "========================================="
        Write-Host ""

    } catch {
        Write-Host ""
        Write-ErrorMsg "========================================="
        Write-ErrorMsg "  构建过程出错: $($_.Exception.Message)"
        Write-ErrorMsg "========================================="
        Write-Host ""
        exit 1
    }
}

Main
