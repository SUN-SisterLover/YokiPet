param([int]$ParentId, [version]$CurrentVersion, [ValidateSet('zh','en')][string]$Language = 'en')

$ErrorActionPreference = 'Stop'
$releaseRoot = 'https://github.com/SUN-SisterLover/YokiPet/releases'

function Text($zh, $en) {
    if ($Language -eq 'zh') { return $zh }
    return $en
}

function Receive-ReleaseFile([uri]$Url, [IO.Stream]$OutputStream, [long]$Limit) {
    for ($i = 0; $i -lt 8; $i++) {
        if ($Url.Scheme -ne 'https' -or -not $Url.IsDefaultPort -or $Url.UserInfo -or
            ($Url.Host -ne 'github.com' -and -not $Url.Host.EndsWith('.githubusercontent.com'))) {
            throw (Text '更新链接无效。' 'Unexpected release host.')
        }
        $request = [Net.HttpWebRequest]::Create($Url)
        $request.UserAgent = 'YokiPet-Updater'
        $request.AllowAutoRedirect = $false
        $request.Timeout = 20000
        $request.ReadWriteTimeout = 30000
        $request.CachePolicy = New-Object Net.Cache.RequestCachePolicy('NoCacheNoStore')
        $response = $request.GetResponse()
        try {
            $status = [int]$response.StatusCode
            if ($status -in 301,302,303,307,308) {
                $Url = [uri]::new($Url, $response.Headers['Location'])
                continue
            }
            if ($status -ne 200 -or $response.ContentLength -gt $Limit) { throw "HTTP $status / size" }
            $inputStream = $response.GetResponseStream()
            try {
                $buf = New-Object byte[] 65536
                $total = 0L
                while (($n = $inputStream.Read($buf, 0, $buf.Length)) -gt 0) {
                    $total += $n
                    if ($total -gt $Limit) { throw (Text '文件过大。' 'File too large.') }
                    $OutputStream.Write($buf, 0, $n)
                }
                return
            } finally { $inputStream.Dispose() }
        } finally { $response.Dispose() }
    }
    throw (Text '更新链接重定向次数过多。' 'Too many redirects.')
}

function Get-ReleaseInfo {
    $memory = New-Object IO.MemoryStream
    try {
        Receive-ReleaseFile "$releaseRoot/latest/download/update.json" $memory 8192
        $m = [Text.Encoding]::UTF8.GetString($memory.ToArray()) | ConvertFrom-Json
    } finally { $memory.Dispose() }
    if ($m.version -cnotmatch '^(0|[1-9]\d{0,4})\.(0|[1-9]\d{0,4})\.(0|[1-9]\d{0,4})$' -or
        $m.sha256 -notmatch '^[a-f0-9]{64}$' -or [long]$m.size -le 0 -or [long]$m.size -gt 128MB) {
        throw (Text '更新信息无效。' 'Invalid update manifest.')
    }
    return $m
}

function Save-VerifiedRelease($release, $path) {
    $stream = [IO.File]::Open($path, 'CreateNew', 'Write', 'None')
    try {
        Receive-ReleaseFile "$releaseRoot/download/v$($release.version)/YokiPet.exe" $stream ([long]$release.size)
        $stream.Flush($true)
    } finally { $stream.Dispose() }
    $reader = [IO.File]::OpenRead($path)
    $hasher = [Security.Cryptography.SHA256]::Create()
    try {
        $hash = [BitConverter]::ToString($hasher.ComputeHash($reader)).Replace('-', '')
        $valid = $reader.Length -eq $release.size -and $hash -eq $release.sha256
    } finally { $hasher.Dispose(); $reader.Dispose() }
    if (-not $valid) {
        throw (Text '下载校验失败，请重新检查更新。' 'Download verification failed. Please retry.')
    }
}

function Show-UpdateMessage($message, $buttons = 'OK', $icon = 'Information') {
    $default = if ($buttons -eq 'YesNo') { 'Button2' } else { 'Button1' }
    return [Windows.Forms.MessageBox]::Show($message, 'YokiPet', $buttons, $icon, $default,
        [Windows.Forms.MessageBoxOptions]::DefaultDesktopOnly)
}

function Install-VerifiedRelease($stage, $target, $backup) {
    [IO.File]::Replace($stage, $target, $backup)
    try {
        $started = Start-Process -FilePath $target -WorkingDirectory (Split-Path $target) -PassThru
        if ($started.WaitForExit(1800) -and $started.ExitCode -ne 0) {
            throw (Text '新版启动失败。' 'The new version could not start.')
        }
    } catch {
        [IO.File]::Replace($backup, $target, [Management.Automation.Language.NullString]::Value)
        throw
    }
    try { [IO.File]::Delete($backup) } catch { Write-Verbose 'Backup is still in use.' }
}

function Invoke-YokiPetUpdate {
    Add-Type -AssemblyName System.Windows.Forms
    [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
    $signal = $null
    $parentProcess = $null
    $stage = $null
    $closed = $false
    try {
        $parentProcess = [Diagnostics.Process]::GetProcessById($ParentId)
        $target = $parentProcess.MainModule.FileName
        $signal = [Threading.EventWaitHandle]::OpenExisting("Local\YokiPet.Update.$ParentId")
        $release = Get-ReleaseInfo
        if ([version]$release.version -le $CurrentVersion) {
            [void](Show-UpdateMessage (Text "当前已是最新版本（$CurrentVersion）。" "You're up to date ($CurrentVersion)."))
            return
        }
        $v = $release.version
        $message = Text "发现新版本 $v。下载并重启桌宠？排单、设置和导入的角色会保留。临时参考窗和计时会关闭。" "Download version $v and restart? Your saved data is kept. Temporary references and timers will close."
        if ((Show-UpdateMessage $message 'YesNo' 'Question') -ne 'Yes') { return }
        $unique = [Guid]::NewGuid().ToString('N')
        $stage = "$target.$unique.download"
        $backup = "$target.$unique.backup"
        Save-VerifiedRelease $release $stage
        if ($parentProcess.HasExited) { return }
        [void]$signal.Set()
        if (-not $parentProcess.WaitForExit(30000)) { throw (Text '桌宠未能及时退出。' 'Timed out waiting for YokiPet to close.') }
        $closed = $true
        Install-VerifiedRelease $stage $target $backup
        $closed = $false
    } catch {
        $reason = $_.Exception.Message
        if ($closed -and [IO.File]::Exists($target)) {
            try { Start-Process -FilePath $target -WorkingDirectory (Split-Path $target) } catch {}
        }
        [void](Show-UpdateMessage (Text "更新未完成。$reason" "Update did not finish. $reason") 'OK' 'Warning')
    } finally {
        if ($signal) { $signal.Dispose() }
        if ($parentProcess) { $parentProcess.Dispose() }
        if ($stage -and [IO.File]::Exists($stage)) { [IO.File]::Delete($stage) }
    }
}

if ($MyInvocation.InvocationName -ne '.') { Invoke-YokiPetUpdate }

