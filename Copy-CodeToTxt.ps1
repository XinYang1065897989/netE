<#
.SYNOPSIS
    Copy .h and .cxx files to .txt suffix, keeping subdirectory structure.
.DESCRIPTION
    Compatible with Windows PowerShell 5.1 (.NET Framework 4.x).
    1. Uses/creates a 'txt' folder in the source path as output dir.
    2. Force overwrites existing files.
    3. Keeps original subdirectory structure safely (no GetRelativePath).
.PARAMETER Path
    Source directory. Default is current directory.
.PARAMETER OutputDirName
    Output folder name. Default is 'txt'.
#>

param (
    [Parameter(Mandatory=$false)]
    [string]$Path = ".",

    [Parameter(Mandatory=$false)]
    [string]$OutputDirName = "txt"
)

# [FIX 1] Force a REAL string path. Resolve-Path returns a PathInfo object,
#         not a string -> .Length was wrong before, producing illegal paths.
$SourceFullPath = (Resolve-Path -Path $Path -ErrorAction Stop).Path

# Output dir absolute path, create if missing
$OutputFullPath = Join-Path -Path $SourceFullPath -ChildPath $OutputDirName
if (-not (Test-Path $OutputFullPath)) {
    New-Item -Path $OutputFullPath -ItemType Directory | Out-Null
    Write-Host "Directory created: $OutputFullPath" -ForegroundColor Cyan
} else {
    Write-Host "Output directory exists: $OutputFullPath" -ForegroundColor Cyan
}

Write-Host "Scanning source directory: $SourceFullPath" -ForegroundColor Cyan

$Extensions = @("*.h", "*.cxx")

# [FIX 2] Exclude the output dir itself by full-path prefix (robust).
$Files = Get-ChildItem -Path $SourceFullPath -Include $Extensions -Recurse -File | Where-Object {
    $_.FullName -notlike "$OutputFullPath\*"
}

if (-not $Files) {
    Write-Host "Warning: No .h or .cxx files found." -ForegroundColor Yellow
    return
}

$SuccessCount = 0

foreach ($File in $Files) {
    # [FIX 3] Pure string relative path -> works on .NET Framework.
    #         Do NOT use [System.IO.Path]::GetRelativePath (not available in PS 5.1).
    $DirName = $File.DirectoryName
    if ($DirName -eq $SourceFullPath) {
        $TargetDir = $OutputFullPath
        $RelForShow = ""
    } else {
        $RelativeDir = $DirName.Substring($SourceFullPath.Length).Trim('\')
        $TargetDir = Join-Path -Path $OutputFullPath -ChildPath $RelativeDir
        $RelForShow = $RelativeDir
    }

    if (-not (Test-Path $TargetDir)) {
        New-Item -Path $TargetDir -ItemType Directory -Force | Out-Null
    }

    $NewName = $File.Name + ".txt"
    $NewFilePath = Join-Path -Path $TargetDir -ChildPath $NewName

    try {
        Copy-Item -Path $File.FullName -Destination $NewFilePath -Force -ErrorAction Stop
        if ($RelForShow -eq "") {
            Write-Host "Copied: $($File.Name) -> $NewName" -ForegroundColor Green
        } else {
            Write-Host "Copied: $($File.Name) -> $RelForShow\$NewName" -ForegroundColor Green
        }
        $SuccessCount++
    }
    catch {
        Write-Host "Failed to copy: $($File.Name) - $_" -ForegroundColor Red
    }
}

Write-Host "`nProcessing completed!" -ForegroundColor Cyan
Write-Host "   Successfully copied: $SuccessCount files"
Write-Host "   Output location: $OutputFullPath" -ForegroundColor Yellow