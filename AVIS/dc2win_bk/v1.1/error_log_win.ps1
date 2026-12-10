# get_crash_logs.ps1
$events = Get-WinEvent -FilterHashtable @{
    LogName      = 'Application'
    ProviderName = 'Application Error'
} -MaxEvents 3 -ErrorAction SilentlyContinue

if ($events) {
    $events | Format-List TimeCreated, Message
} else {
    Write-Host "No recent Application Error events found."
}
pause