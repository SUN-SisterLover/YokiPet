$ErrorActionPreference = 'Stop'
$source = Join-Path (Split-Path $PSScriptRoot) 'scripts/windows-update.ps1'
. ([ScriptBlock]::Create([IO.File]::ReadAllText($source)))
$root = Join-Path ([IO.Path]::GetTempPath()) ('yokipet-update-test-' + [guid]::NewGuid().ToString('N'))
[void][IO.Directory]::CreateDirectory($root)

# Substitute only the network and process launch. Use real files, hashes and atomic replacement.
function Receive-ReleaseFile($Url, $OutputStream, $Limit) {
    $bytes = if ($Url -like '*/update.json') {
        [Text.Encoding]::UTF8.GetBytes(($manifest | ConvertTo-Json -Compress))
    } elseif ($Url -eq "$releaseRoot/download/v0.1.10/YokiPet.exe") { $sample }
    else { throw 'Unexpected download URL' }
    $OutputStream.Write($bytes, 0, $bytes.Length)
}
function Start-Process($FilePath, $WorkingDirectory, [switch]$PassThru) {
    if ($failLaunch) { throw 'Simulated launch failure' }
    return [Diagnostics.Process]::GetCurrentProcess()
}
try {
    $target = Join-Path $root 'YokiPet.exe'
    $stage = Join-Path $root 'incoming'
    $backup = Join-Path $root 'backup'
    [IO.File]::WriteAllText($target, 'old')
    $sample = [Text.Encoding]::UTF8.GetBytes('new')
    $expected = [BitConverter]::ToString([Security.Cryptography.SHA256]::Create().ComputeHash($sample)).Replace('-','')
    $manifest = @{version='0.1.10'; size=3; sha256=$expected}
    $release = Get-ReleaseInfo
    if ([version]$release.version -le [version]'0.1.9') { throw 'Wrong version ordering' }
    Save-VerifiedRelease $release $stage
    $failLaunch = $true
    try { Install-VerifiedRelease $stage $target $backup } catch {
        if ($_.Exception.Message -notlike '*Simulated launch failure*') { throw }
    }
    if ([IO.File]::ReadAllText($target) -ne 'old') { throw 'Rollback failed' }
    Save-VerifiedRelease $release $stage
    $failLaunch = $false
    Install-VerifiedRelease $stage $target $backup
    if ([IO.File]::ReadAllText($target) -ne 'new' -or [IO.File]::Exists($backup)) { throw 'Install failed' }
    $manifest.sha256 = '0' * 64
    $rejected = $false
    try { Save-VerifiedRelease (Get-ReleaseInfo) $stage } catch { $rejected = $true }
    if (-not $rejected) { throw 'Invalid digest accepted' }
    $manifest.version = 'bad/version'
    $rejected = $false
    try { Get-ReleaseInfo } catch { $rejected = $true }
    if (-not $rejected) { throw 'Invalid version accepted' }
} finally {
    foreach ($file in @($target,$backup,$stage)) { if ($file) { [IO.File]::Delete($file) } }
    [IO.Directory]::Delete($root)
}

