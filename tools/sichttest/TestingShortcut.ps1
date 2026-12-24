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
    $exePfad = [System.IO.Path]::GetFullPath($Exe)
    if (-not (Test-Path -LiteralPath $exePfad)) {
        Write-Host "[Sichttest] Warning: $exePfad is missing - no shortcut created"
        exit 0
    }
    $ordner = Split-Path -Parent $exePfad
    $name = (Split-Path -Leaf $exePfad) + ' - Testing.lnk'
    $ziel = Join-Path $ordner $name

    $shell = New-Object -ComObject WScript.Shell
    $lnk = $shell.CreateShortcut($ziel)
    $lnk.TargetPath = $exePfad
    $lnk.Arguments = '--testing'
    $lnk.WorkingDirectory = $ordner
    $lnk.Description = 'Start LumiViz with the Sichttest control (--testing)'
    $lnk.Save()
    Write-Host "[Sichttest] $name"
}
catch {
    Write-Host "[Sichttest] Warning: shortcut not created - $($_.Exception.Message)"
}
exit 0
