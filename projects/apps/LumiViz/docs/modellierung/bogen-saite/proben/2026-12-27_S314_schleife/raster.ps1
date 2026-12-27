# Raster: Welle (S312) gegen Moden. raster.ps1 -Satz g|d -Ordner <ordner mit pruef.exe>
param([string]$Satz = 'g', [string]$Ordner, [int]$Threads = 5)
$s = $PSScriptRoot
$proben = "$s\.."
$k = (Resolve-Path "$proben\2026-12-26_S312_koerper_cello.txt").Path
$o = "$Ordner\aus"; New-Item -ItemType Directory -Force $o | Out-Null
$l = if ($Satz -eq 'g') {
    $g = @('saite=G2', 'gesetz=thermisch', 'vb=0.05', 'beschl=0.5', 'helmholtz=0', 'dauer=1.5', 'beta0=0.04', 'beta1=0.15', 'kraft0=0.2', 'kraft1=6.5')
    @{ n = 'g_welle48'; a = $g + 'fs=48000' }, @{ n = 'g_welle96'; a = $g + 'fs=96000' }, @{ n = 'g_modal96'; a = $g + 'fs=96000', 'bauart=modal' }, @{ n = 'g_modal48'; a = $g + 'fs=48000', 'bauart=modal' }
} else {
    $g = @('saite=D3', 'gesetz=klassisch', 'vb=0.05')
    @{ n = 'd_welle96'; a = $g + 'fs=96000' }, @{ n = 'd_modal96'; a = $g + 'fs=96000', 'bauart=modal' },
    @{ n = 'd_welle192k'; a = $g + 'fs=192000', "koerper=$k" }, @{ n = 'd_modal96k'; a = $g + 'fs=96000', 'bauart=modal', "koerper=$k" }
}
foreach ($x in $l) { & "$Ordner\pruef.exe" raster @($x.a) "threads=$Threads" "aus=$o\$($x.n)" }
