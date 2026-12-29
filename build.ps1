param(
    [string]$SdkDirectory = "$PSScriptRoot/../earthworks-mod/external/TesmioLoader/src",
    [string]$VisualStudio = "${env:ProgramFiles}/Microsoft Visual Studio/2022/Community",
    [switch]$SkipTests,
    [string]$UiSdkDirectory = "$PSScriptRoot/../wrsr-vanilla-ui-extender/include"
)

$ErrorActionPreference = 'Stop'
# Keep the escaped quotes in the MSVC version definition on PowerShell 7.3+.
$PSNativeCommandArgumentPassing = 'Legacy'
$sdk = (Resolve-Path -LiteralPath $SdkDirectory).Path
if (-not (Test-Path -LiteralPath (Join-Path $sdk 'tesmio_api.h') -PathType Leaf)) {
    throw 'Set SdkDirectory to the directory that contains the TesmioLoader API 4 header.'
}
if (-not (Test-Path -LiteralPath (Join-Path $UiSdkDirectory 'vanilla_ui_extender_api.h') -PathType Leaf)) {
    throw 'Set UiSdkDirectory to the directory that contains the Vanilla UI Extender 1.20 or later header.'
}
$uiSdk = (Resolve-Path -LiteralPath $UiSdkDirectory).Path

Import-Module (Join-Path $VisualStudio 'Common7/Tools/Microsoft.VisualStudio.DevShell.dll')
Enter-VsDevShell -VsInstallPath $VisualStudio -SkipAutomaticLocation -DevCmdArguments '-arch=x64 -host_arch=x64'

$outputDirectory = Join-Path $PSScriptRoot 'build'
New-Item -ItemType Directory -Path $outputDirectory -Force | Out-Null
$version = (Get-Content -LiteralPath (Join-Path $PSScriptRoot 'VERSION') -TotalCount 1).Trim()

function Invoke-Assembler([string]$Source) {
    $object = [IO.Path]::GetFileNameWithoutExtension($Source) + '.obj'
    & ml64.exe /nologo /c "/Fo$object" (Join-Path $PSScriptRoot $Source) | Out-Host
    if ($LASTEXITCODE -ne 0) {
        throw "The assembler returned exit code $LASTEXITCODE for $Source."
    }
    $object
}

Push-Location -LiteralPath $outputDirectory
try {
    $stubs = Invoke-Assembler 'src/source_row.asm'
    & cl.exe /nologo /LD /MT /O2 /std:c++20 /EHsc /W4 /WX /permissive- /DWIN32_LEAN_AND_MEAN /DNOMINMAX `
        "/DCONSTRUCTION_RESOURCES_VERSION=\`"$version\`"" "/I$sdk" "/I$uiSdk" "/I$PSScriptRoot/include" /FeConstructionResources.dll `
        (Join-Path $PSScriptRoot 'src/plugin.cpp') $stubs bcrypt.lib
    if ($LASTEXITCODE -ne 0) {
        throw "The compiler returned exit code $LASTEXITCODE."
    }
    $buildConfig = Join-Path $outputDirectory 'ConstructionResources.ini'
    if (-not (Test-Path -LiteralPath $buildConfig)) {
        Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'ConstructionResources.ini') -Destination $buildConfig
    }

    if (-not $SkipTests) {
        $testSources = Get-ChildItem -LiteralPath (Join-Path $PSScriptRoot 'tests') -Filter '*_test.cpp'
        foreach ($test in $testSources) {
            $exe = Join-Path $outputDirectory ($test.BaseName + '.exe')
            $testArgs = @()
            if ($test.BaseName -eq 'source_row_test') {
                $testArgs = @($stubs, (Invoke-Assembler 'tests/source_row_thunks.asm'))
            } elseif ($test.BaseName -eq 'hook_test') {
                $testArgs = @("/I$sdk", "/I$uiSdk")
            } elseif ($test.BaseName -eq 'startup_test') {
                $testArgs = @("/I$sdk", 'ConstructionResources.lib')
            }
            & cl.exe /nologo /MT /O2 /DNDEBUG /std:c++20 /EHsc /W4 /WX /permissive- "/Fe$exe" "/Fo$($test.BaseName).obj" $test.FullName @testArgs
            if ($LASTEXITCODE -ne 0) {
                throw "The compiler returned exit code $LASTEXITCODE for $($test.Name)."
            }
            & $exe
            if ($LASTEXITCODE -ne 0) {
                throw "$($test.Name) failed with exit code $LASTEXITCODE."
            }
            Write-Host "$($test.BaseName): passed"
        }
    }
}
finally {
    Pop-Location
}
