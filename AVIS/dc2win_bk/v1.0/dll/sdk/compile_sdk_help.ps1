$ErrorActionPreference = "Stop"

$RootDir = $PSScriptRoot
$TemplatePath = Join-Path $RootDir "sdk_template.html"
$OutputPath = Join-Path $RootDir "sdk_help.html"

if (-not (Test-Path -LiteralPath $TemplatePath)) {
    Write-Error "Missing sdk_template.html in $RootDir"
    exit 1
}

$XmlFiles = Get-ChildItem -LiteralPath $RootDir -Filter "sdk_*.xml" | Sort-Object Name
if ($XmlFiles.Count -eq 0) {
    Write-Error "No sdk_*.xml files found in $RootDir"
    exit 1
}

$ModulesMap = [ordered]@{}
foreach ($File in $XmlFiles) {
    Write-Host "Packing $($File.Name)..."
    $Content = [System.IO.File]::ReadAllText($File.FullName, [System.Text.Encoding]::UTF8)
    # Strip UTF-8 BOM and any leading blank lines/whitespace before <?xml
    $Content = $Content.TrimStart([char]0xFEFF).Trim()
    $ModulesMap[$File.Name] = $Content
}

$JsonPayload = $ModulesMap | ConvertTo-Json -Compress
$JsonPayload = $JsonPayload -replace '</script>', '<\/script>'

$TemplateHtml = [System.IO.File]::ReadAllText($TemplatePath, [System.Text.Encoding]::UTF8)
$Placeholder = '/*__SDK_DATA_PAYLOAD__*/ {}'

if (-not $TemplateHtml.Contains($Placeholder)) {
    Write-Error "Placeholder '$Placeholder' not found in sdk_template.html"
    exit 1
}

$CompiledHtml = $TemplateHtml.Replace($Placeholder, $JsonPayload)
[System.IO.File]::WriteAllText($OutputPath, $CompiledHtml, [System.Text.Encoding]::UTF8)

Write-Host "Successfully compiled $($XmlFiles.Count) XML modules into $OutputPath" -ForegroundColor Green
