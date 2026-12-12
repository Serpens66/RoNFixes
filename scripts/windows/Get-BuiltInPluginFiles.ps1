function Get-BuiltInPluginFiles {
    param([Parameter(Mandatory=$true)][string]$Directory)

    $inventory = 'built-in-plugins.txt'
    $plugins = [IO.File]::ReadAllLines((Join-Path $Directory $inventory))
    if (!$plugins.Length) { throw "Empty plugin inventory: $inventory" }
    $seen = @{}
    foreach ($plugin in $plugins) {
        if ($plugin -cnotmatch '^[a-z0-9_]+\.dll$' -or $seen.ContainsKey($plugin)) {
            throw "Invalid or duplicate plugin in inventory: $plugin"
        }
        $seen[$plugin] = $true
        $relative = "plugins/$plugin"
        if (!(Test-Path -LiteralPath (Join-Path $Directory $relative) -PathType Leaf)) {
            throw "Plugin listed in inventory is missing: $relative"
        }
        $relative
    }
    $inventory
}
