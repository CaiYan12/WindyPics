<# 
.SYNOPSIS
    WindyPics 一站式构建脚本
.DESCRIPTION
    自动检测 Qt6 → CMake 配置 → 编译 → windeployqt 部署 → 封装 dist 发布包。
    生成 compile_commands.json 供 VSCode IntelliSense 使用。
.PARAMETER Action
    build    (默认) 完整构建：配置 + 编译 + 部署 + 封装
    clean    清理 build/ 后完整构建
    rebuild  完全重建（清理 build/ + dist/）
    configure 仅 CMake 配置
    dist     仅从现有 build 重新封装 dist（不编译）
    run      完整构建后启动程序
.EXAMPLE
    .\build.ps1              # 默认完整构建
    .\build.ps1 rebuild      # 完全重建
    .\build.ps1 dist         # 仅重新封装 dist
    .\build.ps1 run          # 构建并启动
#>

param(
    [ValidateSet("build", "clean", "configure", "rebuild", "dist", "run")]
    [string]$Action = "build"
)

$ErrorActionPreference = "Stop"
$ScriptDir    = Split-Path -Parent $MyInvocation.MyCommand.Path
$ProjectRoot  = $ScriptDir
$BuildDir     = Join-Path $ScriptDir "build"
$DistDir      = Join-Path $ScriptDir "dist\WindyPics"

# ═══════════════════════════════════════════════════════
#  脚本级状态（跨函数共享）
# ═══════════════════════════════════════════════════════
$script:QtPrefix      = $null
$script:CmakePath     = $null
$script:ExePath       = $null
$script:GeneratorInfo = $null

# ═══════════════════════════════════════════════════════
#  终端颜色
# ═══════════════════════════════════════════════════════
function Write-Info    { Write-Host "[INFO]    $args" -ForegroundColor Cyan }
function Write-Success { Write-Host "[SUCCESS] $args" -ForegroundColor Green }
function Write-Warn    { Write-Host "[WARNING] $args" -ForegroundColor Yellow }
function Write-ErrorMsg { Write-Host "[ERROR]   $args" -ForegroundColor Red }
function Write-Step    { Write-Host "`n>> $args" -ForegroundColor Magenta }

# ═══════════════════════════════════════════════════════
#  Qt6 自动检测
# ═══════════════════════════════════════════════════════
function Find-Qt6Prefix {
    Write-Step "Step 1/5 — 定位 Qt6 环境"
    $qtPrefix = $null

    # 策略 1：环境变量 Qt6_DIR
    if ($env:Qt6_DIR) {
        $candidate = $env:Qt6_DIR
        if ((Test-Path (Join-Path $candidate "bin\qmake.exe")) -or
            (Test-Path (Join-Path $candidate "lib\cmake\Qt6"))) {
            $qtPrefix = $candidate
            Write-Success "通过 Qt6_DIR 环境变量: $qtPrefix"
            return $qtPrefix
        }
        Write-Warn "Qt6_DIR='$candidate' 但未找到有效安装"
    }

    # 策略 2：PATH 中的 qmake6 / qmake
    foreach ($cmd in @("qmake6.exe", "qmake.exe")) {
        $found = Get-Command $cmd -ErrorAction SilentlyContinue
        if (-not $found) { continue }
        try {
            $prefix = (& $found.Source -query QT_INSTALL_PREFIX 2>&1).Trim()
            $ver    = (& $found.Source -query QT_VERSION 2>&1).Trim()
            if ($prefix -and (Test-Path (Join-Path $prefix "bin\qmake.exe")) -and $ver -match "^6\.") {
                $qtPrefix = $prefix
                Write-Success "通过 PATH 中 qmake: $qtPrefix (v$ver)"
                return $qtPrefix
            } elseif ($ver -and $ver -notmatch "^6\.") {
                Write-Warn "找到 qmake 但版本为 $ver，需要 Qt 6.x"
            }
        } catch { }
    }

    # 策略 3：扫描常见安装目录
    $searchRoots = @("C:\Qt", "$env:USERPROFILE\Qt", "D:\Qt", "C:\Program Files\Qt")
    $bestVersion = [version]"0.0"
    $bestPath    = $null

    foreach ($root in $searchRoots) {
        if (-not (Test-Path $root)) { continue }
        $qt6Dirs = Get-ChildItem $root -Directory -ErrorAction SilentlyContinue |
                   Where-Object { $_.Name -match "^6\.\d" } | Sort-Object Name -Descending
        foreach ($verDir in $qt6Dirs) {
            $compDirs = Get-ChildItem $verDir.FullName -Directory -ErrorAction SilentlyContinue |
                        Where-Object { $_.Name -match "mingw|msvc|win64|clang" } | Sort-Object Name
            foreach ($compDir in $compDirs) {
                $qmake = Join-Path $compDir.FullName "bin\qmake.exe"
                if (-not (Test-Path $qmake)) { continue }
                try {
                    $verStr = (& $qmake -query QT_VERSION 2>&1).Trim()
                    if ($verStr -match "^6\.\d") {
                        $thisVer = [version]$verStr
                        if ($thisVer -gt $bestVersion) { $bestVersion = $thisVer; $bestPath = $compDir.FullName }
                    }
                } catch { }
            }
        }
    }

    if ($bestPath) {
        $qtPrefix = $bestPath
        Write-Success "通过目录扫描: $qtPrefix (v$bestVersion)"
        return $qtPrefix
    }

    Write-ErrorMsg "未找到 Qt6！请设置 `$env:Qt6_DIR 或安装 Qt6 到 C:\Qt\6.x.x\"
    return $null
}

# ═══════════════════════════════════════════════════════
#  CMake 定位
# ═══════════════════════════════════════════════════════
function Find-CMake {
    # 先查 PATH
    $cmake = Get-Command "cmake.exe" -ErrorAction SilentlyContinue
    if ($cmake) {
        Write-Info "CMake: $($cmake.Source)"
        return $cmake.Source
    }

    # 再到 Qt 自带路径
    $candidates = @(
        (Join-Path $script:QtPrefix "bin\cmake.exe"),
        "C:\Qt\Tools\CMake_64\bin\cmake.exe",
        "${env:ProgramFiles}\CMake\bin\cmake.exe",
        "C:\Program Files\CMake\bin\cmake.exe"
    )
    foreach ($cand in $candidates) {
        if (Test-Path $cand) {
            Write-Info "CMake: $cand"
            return $cand
        }
    }

    throw "未找到 cmake.exe！请安装 CMake 并添加到 PATH"
}

# ═══════════════════════════════════════════════════════
#  构建生成器检测
# ═══════════════════════════════════════════════════════
function Find-BuildGenerator {
    param([string]$QtPrefix)

    $qtCompilerType = "unknown"
    if ($QtPrefix -match "mingw")     { $qtCompilerType = "mingw" }
    elseif ($QtPrefix -match "msvc")  { $qtCompilerType = "msvc" }
    elseif ($QtPrefix -match "clang") { $qtCompilerType = "clang" }
    Write-Info "Qt 编译器类型: $qtCompilerType"

    if ($qtCompilerType -eq "mingw") {
        $possible = @(
            "C:\Qt\Tools\mingw1310_64\bin\mingw32-make.exe",
            "C:\Qt\Tools\mingw1120_64\bin\mingw32-make.exe",
            "C:\Qt\Tools\mingw810_64\bin\mingw32-make.exe"
        )
        foreach ($p in $possible) {
            if (Test-Path $p) {
                Write-Info "MinGW Makefiles: $p"
                return @{ Generator = "MinGW Makefiles"; MakeProgram = $p; CompilerType = "mingw" }
            }
        }
        $fallback = Get-Command "mingw32-make.exe" -ErrorAction SilentlyContinue
        if ($fallback) {
            Write-Warn "回退 PATH 中 mingw32-make: $($fallback.Source)"
            return @{ Generator = "MinGW Makefiles"; MakeProgram = $fallback.Source; CompilerType = "mingw" }
        }
    }

    if ($qtCompilerType -eq "msvc") {
        $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
        if (Test-Path $vswhere) {
            $vsPath = & $vswhere -latest -products * -property installationPath 2>&1
            if ($vsPath) {
                Write-Info "Visual Studio: $vsPath"
                return @{ Generator = "Visual Studio 17 2022"; MakeProgram = $null; CompilerType = "msvc" }
            }
        }
    }

    $ninja = Get-Command "ninja.exe" -ErrorAction SilentlyContinue
    if ($ninja) { Write-Info "Ninja: $($ninja.Source)"; return @{ Generator = "Ninja"; MakeProgram = $null; CompilerType = "ninja" } }

    $mingw = Get-Command "mingw32-make.exe" -ErrorAction SilentlyContinue
    if ($mingw) { Write-Info "MinGW Makefiles (兜底): $($mingw.Source)"; return @{ Generator = "MinGW Makefiles"; MakeProgram = $mingw.Source; CompilerType = "mingw" } }

    Write-Info "使用 CMake 默认生成器"
    return @{ Generator = $null; MakeProgram = $null; CompilerType = $null }
}

# ═══════════════════════════════════════════════════════
#  清理
# ═══════════════════════════════════════════════════════
function Invoke-Clean {
    Write-Step "Step 0 — 清理"
    if (Test-Path $BuildDir) {
        Write-Info "删除构建目录: $BuildDir"
        Remove-Item -Recurse -Force $BuildDir -ErrorAction SilentlyContinue
    }
    if ($Action -eq "rebuild") {
        if (Test-Path $DistDir) {
            Write-Info "删除发布目录: $DistDir"
            Remove-Item -Recurse -Force $DistDir -ErrorAction SilentlyContinue
        }
    }
    Write-Success "清理完成"
}

# ═══════════════════════════════════════════════════════
#  CMake 配置
# ═══════════════════════════════════════════════════════
function Invoke-Configure {
    Write-Step "Step 2/5 — CMake 配置"

    $gen = $script:GeneratorInfo
    Write-Info "Qt6 Prefix : $($script:QtPrefix)"
    Write-Info "Build Dir  : $BuildDir"
    Write-Info "Generator  : $($gen.Generator)"

    # 生成器变更自动清理
    $cacheFile = Join-Path $BuildDir "CMakeCache.txt"
    if ((Test-Path $cacheFile) -and $gen.Generator) {
        $cachedGen = (Select-String -Path $cacheFile -Pattern "CMAKE_GENERATOR:INTERNAL=(.+)" -ErrorAction SilentlyContinue |
                      ForEach-Object { $_.Matches.Groups[1].Value })
        if ($cachedGen -and $cachedGen -ne $gen.Generator) {
            Write-Warn "生成器变更: $cachedGen → $($gen.Generator)，自动清理缓存..."
            Remove-Item -Recurse -Force $BuildDir
        }
    }

    $cmakeArgs = @("-S", $ScriptDir, "-B", $BuildDir)
    if ($gen.Generator)  { $cmakeArgs += @("-G", $gen.Generator) }
    if ($gen.MakeProgram) { $cmakeArgs += @("-DCMAKE_MAKE_PROGRAM=$($gen.MakeProgram)") }

    $cmakeArgs += @(
        "-DCMAKE_PREFIX_PATH=$($script:QtPrefix)",
        "-DCMAKE_BUILD_TYPE=Release",
        "-DCMAKE_EXPORT_COMPILE_COMMANDS=ON"
    )

    # MinGW 显式指定编译器
    if ($gen.CompilerType -eq "mingw" -and $gen.MakeProgram) {
        $mingwBin = Split-Path -Parent $gen.MakeProgram
        $gcc = Join-Path $mingwBin "gcc.exe"
        $gxx = Join-Path $mingwBin "g++.exe"
        if ((Test-Path $gcc) -and (Test-Path $gxx)) {
            $cmakeArgs += @("-DCMAKE_C_COMPILER=$gcc", "-DCMAKE_CXX_COMPILER=$gxx")
        }
    }

    Write-Info "运行: cmake $($cmakeArgs -join ' ')"
    & $script:CmakePath @cmakeArgs 2>&1 | ForEach-Object {
        if      ($_ -match "error|Error|CMake Error") { Write-Host "  $_" -ForegroundColor Red }
        elseif  ($_ -match "warning|Warning|CMake Warning") { Write-Host "  $_" -ForegroundColor Yellow }
        else    { Write-Host "  $_" -ForegroundColor DarkGray }
    }
    if ($LASTEXITCODE -ne 0) { throw "CMake 配置失败" }

    Write-Success "CMake 配置完成"
    $cc = Join-Path $BuildDir "compile_commands.json"
    if (Test-Path $cc) { Write-Success "compile_commands.json 已生成" }
}

# ═══════════════════════════════════════════════════════
#  编译
# ═══════════════════════════════════════════════════════
function Invoke-Build {
    Write-Step "Step 3/5 — 编译"

    $cpuCount = [Environment]::ProcessorCount
    $jobCount = [Math]::Max(1, $cpuCount - 2)  # 留两个核给系统

    Write-Info "并行任务数: $jobCount / $cpuCount 核"
    $startTime = Get-Date

    & $script:CmakePath --build $BuildDir --config Release --parallel $jobCount 2>&1 | ForEach-Object {
        if      ($_ -match "error\s|fatal error") { Write-Host "  $_" -ForegroundColor Red }
        elseif  ($_ -match "warning\s")            { Write-Host "  $_" -ForegroundColor Yellow }
        else                                        { Write-Host "  $_" -ForegroundColor DarkGray }
    }
    if ($LASTEXITCODE -ne 0) { throw "编译失败" }

    $duration = ((Get-Date) - $startTime).TotalSeconds.ToString("0.0")
    Write-Success "编译成功 — ${duration}s"

    # 定位可执行文件
    $exeCandidates = @(
        (Join-Path $BuildDir "WindyPics.exe"),
        (Join-Path $BuildDir "Release\WindyPics.exe"),
        (Join-Path $BuildDir "bin\WindyPics.exe")
    )
    foreach ($p in $exeCandidates) {
        if (Test-Path $p) { $script:ExePath = $p; Write-Success "产物: $p"; return }
    }
    throw "编译成功但未找到 WindyPics.exe"
}

# ═══════════════════════════════════════════════════════
#  部署 Qt DLL + 封装 dist
# ═══════════════════════════════════════════════════════
function Invoke-Deploy {
    Write-Step "Step 4/5 — 部署 Qt 运行库"

    $windeployqt = Join-Path $script:QtPrefix "bin\windeployqt.exe"
    if (-not (Test-Path $windeployqt)) {
        Write-Warn "未找到 windeployqt.exe，跳过 DLL 部署"
        Write-Info "  手动运行: windeployqt $($script:ExePath)"
        return
    }

    $buildExeDir = Split-Path -Parent $script:ExePath

    # 第一步：windeployqt 部署到构建目录（就地）
    Write-Info "部署 DLL 到构建目录..."
    Push-Location $buildExeDir
    try {
        & $windeployqt $script:ExePath --release --no-translations 2>&1 | ForEach-Object {
            Write-Host "  $_" -ForegroundColor DarkGray
        }
    } finally { Pop-Location }

    if ($LASTEXITCODE -ne 0) { Write-Warn "windeployqt 返回非零，DLL 可能不完整" }

    # 第二步：复制到 dist/WindyPics
    Write-Info "复制发布文件到 dist/WindyPics..."
    if (Test-Path $DistDir) { Remove-Item -Recurse -Force $DistDir }
    New-Item -ItemType Directory -Force -Path $DistDir | Out-Null

    # 复制 exe + dll + 插件目录
    Copy-Item $script:ExePath $DistDir -Force
    Get-ChildItem $buildExeDir -Filter "*.dll" | Copy-Item -Destination $DistDir -Force

    $pluginDirs = @("platforms","styles","imageformats","iconengines","networkinformation","tls","generic")
    foreach ($dir in $pluginDirs) {
        $src = Join-Path $buildExeDir $dir
        if (Test-Path $src) { Copy-Item -Recurse $src (Join-Path $DistDir $dir) -Force }
    }

    # 第三步：清理无关文件
    Write-Info "清理无用文件..."
    $junkPatterns = @("*.ilk", "*.pdb", "*.exp", "*.lib")
    foreach ($pattern in $junkPatterns) {
        Get-ChildItem $DistDir -Filter $pattern -Recurse -ErrorAction SilentlyContinue | Remove-Item -Force
    }

    $fileCount = (Get-ChildItem $DistDir -Recurse -File | Measure-Object).Count
    $totalSize = [math]::Round(((Get-ChildItem $DistDir -Recurse -File | Measure-Object -Property Length -Sum).Sum / 1MB), 1)

    Write-Success "部署完成 — dist/WindyPics/ — $fileCount 个文件, ${totalSize} MB"
}

# ═══════════════════════════════════════════════════════
#  启动程序
# ═══════════════════════════════════════════════════════
function Invoke-Run {
    Write-Step "Step 5/5 — 启动"
    $distExe = Join-Path $DistDir "WindyPics.exe"
    if (-not (Test-Path $distExe)) { throw "dist/WindyPics/WindyPics.exe 不存在，请先构建" }
    Start-Process -FilePath $distExe -WorkingDirectory $DistDir
    Write-Success "WindyPics 已启动"
}

# ═══════════════════════════════════════════════════════
#  主流程
# ═══════════════════════════════════════════════════════
function Main {
    Write-Host ""
    Write-Host "══════════════════════════════════════════" -ForegroundColor Cyan
    Write-Host "  WindyPics Build Script v2.0" -ForegroundColor Cyan
    Write-Host "  Action: $Action" -ForegroundColor Cyan
    Write-Host "══════════════════════════════════════════" -ForegroundColor Cyan
    Write-Host ""

    try {
        # ── 清旧 ────────────────────────────────────────
        if ($Action -in @("clean","rebuild")) { Invoke-Clean }

        # ── dist-only：跳过构建，仅重新封装 ──────────────
        if ($Action -eq "dist") {
            $exeCandidates = @(
                (Join-Path $BuildDir "WindyPics.exe"),
                (Join-Path $BuildDir "Release\WindyPics.exe")
            )
            $found = $false
            foreach ($p in $exeCandidates) {
                if (Test-Path $p) { $script:ExePath = $p; $found = $true; break }
            }
            if (-not $found) { throw "未找到已编译的 WindyPics.exe，请先构建" }
            $script:QtPrefix = Find-Qt6Prefix
            if (-not $script:QtPrefix) { throw "无法定位 Qt6" }
            Invoke-Deploy
            Write-Host ""
            Write-Success "dist/WindyPics/ 已重新封装"
            return
        }

        # ── 检测环境 ────────────────────────────────────
        $script:QtPrefix = Find-Qt6Prefix
        if (-not $script:QtPrefix) {
            Write-Host ""
            Write-ErrorMsg "=================================================="
            Write-ErrorMsg "  未找到 Qt6，请用以下方式之一指定路径："
            Write-ErrorMsg "    1. `$env:Qt6_DIR = 'C:\Qt\6.8.3\mingw_64'"
            Write-ErrorMsg "    2. 将 Qt6 bin 加入 PATH"
            Write-ErrorMsg "    3. 安装到 C:\Qt\6.x.x\"
            Write-ErrorMsg "=================================================="
            exit 1
        }

        $script:CmakePath     = Find-CMake
        $script:GeneratorInfo = Find-BuildGenerator -QtPrefix $script:QtPrefix

        # ── 配置 ────────────────────────────────────────
        Invoke-Configure

        # ── 编译 ────────────────────────────────────────
        if ($Action -ne "configure") {
            Invoke-Build
            Invoke-Deploy
        }

        # ── 运行 ────────────────────────────────────────
        if ($Action -eq "run") { Invoke-Run }

        Write-Host ""
        Write-Success "=================================================="
        Write-Success "  WindyPics — 操作完成"
        Write-Success "=================================================="
        Write-Host ""

    } catch {
        Write-Host ""
        Write-ErrorMsg "=================================================="
        Write-ErrorMsg "  构建失败: $($_.Exception.Message)"
        Write-ErrorMsg "=================================================="
        Write-Host ""
        exit 1
    }
}

Main
