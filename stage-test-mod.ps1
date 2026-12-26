# Copies the test item and its test buildings into the local workshop folder of the game.
# This script does not delete files.
param(
    [string]$GameDirectory = 'D:\SteamLibrary\steamapps\common\SovietRepublic'
)

$ErrorActionPreference = 'Stop'

$itemId = '9100000050'
$itemName = 'Construction Resources - Aluminium test'
$buildings = @(
    'cr_aluminium_storage',
    'cr_wood_storage',
    'cr_chemicals_storage',
    'cr_coal_storage'
)

if (Get-Process -Name 'SOVIET64' -ErrorAction SilentlyContinue) {
    throw 'The game is running (SOVIET64). Close the game and run the script again.'
}

$media = Join-Path $GameDirectory 'media_soviet'
if (-not (Test-Path -LiteralPath $media -PathType Container)) {
    throw "The game folder is missing: $media"
}

$source = Join-Path (Join-Path $PSScriptRoot 'test-mod') $itemId
$target = Join-Path (Join-Path $media 'workshop_wip') $itemId
$config = Join-Path $target 'workshopconfig.ini'

if (Test-Path -LiteralPath $config) {
    $pattern = '^\$ITEM_NAME\s+"' + [regex]::Escape($itemName) + '"\s*$'
    if (-not (Select-String -LiteralPath $config -Pattern $pattern -CaseSensitive -Quiet)) {
        throw "The target folder contains a different item: $target"
    }
}

# Each pair is a source file and a target path relative to the item folder.
$types = Join-Path $media 'buildings_types'
$files = @(
    @((Join-Path $source 'workshopconfig.ini'), 'workshopconfig.ini'),
    @((Join-Path $source 'construction_resources.txt'), 'construction_resources.txt')
)
foreach ($building in $buildings) {
    $files += @(
        @((Join-Path $source "$building\building.ini"), "$building\building.ini"),
        @((Join-Path $source "$building\renderconfig.ini"), "$building\renderconfig.ini"),
        @((Join-Path $types 'warehouse_open.bbox'), "$building\building.bbox"),
        @((Join-Path $types 'warehouse_open.fire'), "$building\building.fire"),
        @((Join-Path $media 'editor\tool_warehouse_open.png'), "$building\imagegui.png")
    )
}

# Make sure that all source files are present before the first copy.
foreach ($file in $files) {
    if (-not (Test-Path -LiteralPath $file[0] -PathType Leaf)) {
        throw "A source file is missing: $($file[0])"
    }
}

foreach ($building in $buildings) {
    New-Item -ItemType Directory -Force -Path (Join-Path $target $building) | Out-Null
}

foreach ($file in $files) {
    $destination = Join-Path $target $file[1]
    Copy-Item -LiteralPath $file[0] -Destination $destination -Force
    $expected = (Get-FileHash -LiteralPath $file[0] -Algorithm SHA256).Hash
    $actual = (Get-FileHash -LiteralPath $destination -Algorithm SHA256).Hash
    if ($expected -ne $actual) {
        throw "SHA-256 is different: $destination"
    }
    Write-Output "OK $actual $($file[1])"
}

Write-Output "Test item is in: $target"
