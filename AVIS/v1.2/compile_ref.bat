@echo off
setlocal

set "ROOT=C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\v1.1"
set "PROJ_BASE=%ROOT%\dll\projects"
if not exist "%PROJ_BASE%" set "PROJ_BASE=%ROOT%\dll"
set "MAX_LINES=140"

if not exist "%PROJ_BASE%" (
    echo [ERROR] DLL projects folder not found: %PROJ_BASE%
    pause
    exit /b 1
)

powershell -NoProfile -ExecutionPolicy Bypass -Command ^
  "$base = '%PROJ_BASE%';" ^
  "$maxLines = %MAX_LINES%;" ^
  "$step = $maxLines - 1;" ^
  "$folders = Get-ChildItem -Path $base -Directory | Sort-Object Name;" ^
  "foreach ($dir in $folders) {" ^
  "  $files = Get-ChildItem -Path $dir.FullName -File | Where-Object { $_.Extension -in '.def','.h','.c','.bat' } | Sort-Object Name;" ^
  "  if ($files.Count -eq 0) { continue }" ^
  "  $outDir = Join-Path $dir.FullName 'ref_sections';" ^
  "  if (Test-Path $outDir) { Remove-Item -Path $outDir -Recurse -Force }" ^
  "  New-Item -ItemType Directory -Path $outDir | Out-Null;" ^
  "  $all = New-Object System.Collections.Generic.List[string];" ^
  "  foreach ($f in $files) {" ^
  "    $all.Add('=== FILE: ' + $dir.Name + '\' + $f.Name + ' ===');" ^
  "    foreach ($l in (Get-Content -Path $f.FullName -Encoding UTF8)) { $all.Add($l) }" ^
  "  }" ^
  "  $page = 1;" ^
  "  for ($i = 0; $i -lt $all.Count; $i += $step) {" ^
  "    $end = [Math]::Min($i + $step - 1, $all.Count - 1);" ^
  "    $chunk = @('=== ' + $dir.Name.ToUpper() + ' | PAGE ' + $page.ToString('D2') + ' ===') + $all[$i..$end];" ^
  "    $out = Join-Path $outDir ('PAGE_' + $page.ToString('D2') + '.txt');" ^
  "    [System.IO.File]::WriteAllLines($out, $chunk, [System.Text.Encoding]::UTF8);" ^
  "    $page++;" ^
  "  }" ^
  "  Write-Host ('[OK] ' + $dir.Name + ' -> ' + ($page - 1) + ' page(s) in ' + $outDir);" ^
  "}"

echo.
echo [DONE] Per-project ref_sections generated (<= %MAX_LINES% lines each).
pause
endlocal
