# ==============================================================================
# TestingShortcut.ps1 - creates the shortcut
# "LumiViz.exe - Testing.lnk" next to LumiViz.exe: target the exe, argument --testing,
# working folder the folder of the exe.
#
# Called after every build of LumiViz.exe (CMakeLists.txt in the repo root, block
# [Sichttest]; docs/ui/Composer_Konzept.md paragraph 12.2, seam N25).
# By hand:
#   powershell -NoProfile -ExecutionPolicy Bypass -File TestingShortcut.ps1 -Exe <path to LumiViz.exe>
#
# If creating it fails, the script ends with 0 and a warning - a
# missing shortcut must not abort a build.
# Only ASCII in this file: otherwise Windows PowerShell 5.1 reads it as ANSI.
# ==============================================================================
param(
    [Parameter(Mandatory = $true)][string]$Exe
)

try {
    $exePath = [System.IO.Path]::GetFullPath($Exe)
    if (-not (Test-Path -LiteralPath $exePath)) {
        Write-Host "[Sichttest] Warning: $exePath is missing - no shortcut created"
        exit 0
    }
    $folder = Split-Path -Parent $exePath
    $name = (Split-Path -Leaf $exePath) + ' - Testing.lnk'
    $target = Join-Path $folder $name

    $shell = New-Object -ComObject WScript.Shell
    $lnk = $shell.CreateShortcut($target)
    $lnk.TargetPath = $exePath
    $lnk.Arguments = '--testing'
    $lnk.WorkingDirectory = $folder
    $lnk.Description = 'Start LumiViz with the Sichttest control (--testing)'
    $lnk.Save()
    Write-Host "[Sichttest] $name"
}
catch {
    Write-Host "[Sichttest] Warning: shortcut not created - $($_.Exception.Message)"
}
exit 0
