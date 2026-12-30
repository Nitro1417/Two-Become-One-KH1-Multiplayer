# Builds dll\out\kh1coop.dll (Release). Needs Visual Studio Build Tools 2022 + CMake.
# The tests too: build.ps1 -Targets kh1coop,kh1_harness,kh1_proto_test,link_key_test
param([string[]]$Targets = @("kh1coop"), [string]$MinHook = "")
$ErrorActionPreference = "Stop"
$here = $PSScriptRoot
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath
$build = Join-Path $here "out\build"
$extra = if ($MinHook) { "-DFETCHCONTENT_SOURCE_DIR_MINHOOK=`"$MinHook`"" } else { "" }   # a copy already on this PC
cmd /c "`"$vs\VC\Auxiliary\Build\vcvars64.bat`" >nul && cmake -S `"$here`" -B `"$build`" -G `"NMake Makefiles`" -DCMAKE_BUILD_TYPE=Release $extra && cmake --build `"$build`" --target $($Targets -join ' ')"
if ($LASTEXITCODE) { throw "build failed" }
if ($Targets -contains "kh1coop") {
    Copy-Item (Join-Path $build "kh1coop.dll") (Join-Path $here "out\kh1coop.dll") -Force
    "built: $(Join-Path $here "out\kh1coop.dll")"
}
