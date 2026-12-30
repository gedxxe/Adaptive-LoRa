# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#
# Runs command blocks of a page as they are written, for windows.yml. Dot-source this file, then the block:
#
#     . tools/ci/runbook.ps1
#     . (Get-Block 'py -3.11 -m venv')
#
# Windows PowerShell 5.1 goes on after a program that failed, so each statement gets a check of the exit code.

function Get-Block([string]$Text, [hashtable]$Replace = @{}, [string]$Page = 'docs/en/BENCH_RUNBOOK.md') {
    $ErrorActionPreference = 'Stop'
    $source = [IO.File]::ReadAllText((Resolve-Path $Page).Path)
    $blocks = [regex]::Matches($source, '(?ms)^( *)```(?:sh|powershell)\n(.*?)^ *```')
    # A block with exactly this line, else the one that contains the text.
    $found = @($blocks | Where-Object { ($_.Groups[2].Value -split '\n').Trim() -ceq $Text })
    if (-not $found) { $found = @($blocks | Where-Object { $_.Groups[2].Value.Contains($Text) }) }
    if ($found.Count -ne 1) { throw "$Page has $($found.Count) command blocks with: $Text" }
    # Without the indent of the list, as a reader copies the block from the rendered page.
    $block = $found[0].Groups[2].Value -replace ('(?m)^' + $found[0].Groups[1].Value), ''
    # The longest text first, because a short one can be a part of it.
    foreach ($key in ($Replace.Keys | Sort-Object Length -Descending)) {
        if (-not $block.Contains($key)) { throw "The block with '$Text' has no $key" }
        $block = $block.Replace($key, $Replace[$key])
    }
    $errors = $null
    $tree = [Management.Automation.Language.Parser]::ParseInput($block, [ref]$null, [ref]$errors)
    if ($errors) { throw "PowerShell cannot read the block with '$Text': $($errors[0].Message)" }
    $lines = foreach ($statement in $tree.EndBlock.Statements) {
        $command = $statement.Extent.Text
        Write-Host "PS> $command"
        '$global:LASTEXITCODE = 0'
        $command
        "if (`$LASTEXITCODE -ne 0) { throw ('Exit code ' + `$LASTEXITCODE + ' from: ' + '$($command.Replace("'", "''"))') }"
    }
    return [scriptblock]::Create($lines -join "`n")
}
