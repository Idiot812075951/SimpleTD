param(
    [string]$EngineDir = 'C:\Program Files\Epic Games\UE_5.8\Engine',
    [switch]$SkipBuild
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$project = Join-Path $root 'SimpleTD.uproject'
$build = Join-Path $EngineDir 'Build\BatchFiles\Build.bat'
$editor = Join-Path $EngineDir 'Binaries\Win64\UnrealEditor-Cmd.exe'
$report = Join-Path $root 'Saved\CombatTests'
$log = Join-Path $root 'Saved\Logs\CombatTests.log'
if (-not $SkipBuild) {
    & $build SimpleTDEditor Win64 Development "-Project=$project" -WaitMutex -NoHotReloadFromIDE -NoUnity -MaxParallelActions=6
    if ($LASTEXITCODE -ne 0) { throw "Build failed ($LASTEXITCODE)" }
}

# A successful editor shutdown alone does not guarantee that the selected tests passed.
$started = [DateTime]::UtcNow
& $editor $project -nullrhi -unattended -nop4 -nosound -nosplash -noanalytics -NoLiveCoding -NoLoadStartupMap -culture=en -NoCrashDialog -stdout -FullStdOutLogOutput "-ExecCmds=Automation RunTests SimpleTD.Combat" "-TestExit=Automation Test Queue Empty" "-ReportExportPath=$report" "-abslog=$log" |
    Select-String -Pattern 'LogAutomationController: (Error|Display: Test Completed)|LogWindows: Error: appError called|LogAutomationCommandLine: Display: Found'
if ($LASTEXITCODE -ne 0) { throw "Editor exited with code $LASTEXITCODE. See $log" }
$file = Get-Item -LiteralPath (Join-Path $report 'index.json')
if ($file.LastWriteTimeUtc -lt $started) { throw 'No new automation report' }
$results = Get-Content -LiteralPath $file.FullName -Raw -Encoding UTF8 | ConvertFrom-Json
$results.tests | Select-Object testDisplayName, state, warnings, errors | Format-Table
$failed = @($results.tests | Where-Object { $_.state -ne 'Success' -or $_.errors -gt 0 })
if ($results.tests.Count -eq 0 -or $failed.Count -gt 0) {
    throw "Combat tests failed or missing. See $log"
}
