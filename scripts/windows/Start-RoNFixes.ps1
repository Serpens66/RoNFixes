param(
    [Parameter(Mandatory=$true)][string]$Game,
    [Parameter(ValueFromRemainingArguments=$true)][string[]]$GameArguments
)
$packageDirectory = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..'))
$launcherPath = Join-Path $packageDirectory 'RoNFixesLauncher.exe'
& $launcherPath --game $Game -- @GameArguments
exit $LASTEXITCODE
