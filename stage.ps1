# Run build.ps1 first. Keep the existing Workshop description and preview unless requested.
param(
    [string]$Game = 'D:\SteamLibrary\steamapps\common\SovietRepublic',
    [switch]$UpdateDescription,
    [switch]$UpdateThumbnail
)

$ErrorActionPreference = 'Stop'
$id = '3865869776'
$template = Join-Path $PSScriptRoot "examples\banana-monument\$id"
$root = Get-Item -LiteralPath (Join-Path $Game 'media_soviet\workshop_wip')
$item = Join-Path $root.FullName $id
$version = (Get-Content -LiteralPath "$PSScriptRoot\VERSION" -Raw).Trim()
$dll = Join-Path $PSScriptRoot 'build\ConstructionResources.dll'
if (!$version -or ![Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($dll)).Contains($version + [char]0)) {
    throw "Build Construction Resources $version before staging."
}

$files = [ordered]@{
    'plugins\ConstructionResources.dll' = $dll
    'plugins\ConstructionResources.ini' = "$PSScriptRoot\ConstructionResources.ini"
    'INSTALL.txt' = "$PSScriptRoot\docs\workshop-install.txt"
    'LICENSE' = "$PSScriptRoot\LICENSE"
}
foreach ($file in Get-ChildItem -LiteralPath "$template\BananaMonument" -File) {
    $files["BananaMonument\$($file.Name)"] = $file.FullName
}
if ($UpdateThumbnail -or !(Test-Path -LiteralPath "$item\previewimage.png")) {
    $files['previewimage.png'] = "$PSScriptRoot\workshop-thumbnail.png"
}

if (Test-Path -LiteralPath $item) {
    $entries = @(Get-Item -LiteralPath $item -Force) + @(Get-ChildItem -LiteralPath $item -Recurse -Force)
    foreach ($entry in $entries) {
        if ($entry.Attributes -band [IO.FileAttributes]::ReparsePoint) {
            throw "Unexpected link in the Workshop item at $($entry.FullName)."
        }
        if (!$entry.PSIsContainer) {
            $name = $entry.FullName.Substring($item.Length + 1)
            if (!$files.Contains($name) -and $name -notin 'workshopconfig.ini','previewimage.png') {
                throw "Check the unexpected file $name before staging."
            }
        }
    }
}

# Keep the Workshop item number, owner, visibility, title and building declaration.
$config = Join-Path $item 'workshopconfig.ini'
$new = !(Test-Path -LiteralPath $config)
$source = if ($new) { Join-Path $template 'workshopconfig.ini' } else { $config }
$text = [IO.File]::ReadAllText($source)
if ($text -notmatch ('(?m)^\$ITEM_ID\s+' + $id + '\s*$') -or
    $text -cnotmatch '(?m)^\$OBJECT_BUILDING\s+BananaMonument\s*$') {
    throw "The Workshop item does not match the Banana Monument at $item."
}
if ($new -or $UpdateDescription) {
    $description = [IO.File]::ReadAllText("$PSScriptRoot\docs\workshop-description.txt").TrimEnd()
    $fields = [regex]::Matches($text, '(?m)^\$ITEM_DESC[ \t]+"([^"]*)"[ \t]*\r?$')
    if ($fields.Count -ne 1 -or !$description -or $description.Contains('"')) {
        throw 'Check the quotation marks in the Workshop description.'
    }
    $old = $fields[0].Groups[1]
    $text = $text.Remove($old.Index, $old.Length).Insert($old.Index, $description)
}

$hashes = @{}
foreach ($name in $files.Keys) {
    $hashes[$name] = (Get-FileHash -LiteralPath $files[$name] -Algorithm SHA256).Hash
}
foreach ($name in $files.Keys) {
    $target = Join-Path $item $name
    [IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($target)) | Out-Null
    Copy-Item -LiteralPath $files[$name] -Destination $target -Force
    if ((Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash -ne $hashes[$name]) {
        throw "The staged file differs from its source at $target."
    }
}
if ($new -or $UpdateDescription) {
    [IO.File]::WriteAllText($config, $text, [Text.UTF8Encoding]::new($false))
    if ([IO.File]::ReadAllText($config) -cne $text) { throw 'The Workshop configuration differs.' }
}
Write-Output "Staged Construction Resources $version in $item."
