[CmdletBinding()]
param([switch]$CheckOnly)
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
Set-Location -LiteralPath $root

function Run($program, [string[]]$arguments) {
    & $program @arguments
    if ($LASTEXITCODE -ne 0) { throw "$program 执行失败（$LASTEXITCODE）。请查看上方提示。" }
}

# Windows PowerShell 5.1 treats redirected native stderr as an error record.
function ProbeGh([string[]]$arguments) {
    $ErrorActionPreference = 'Continue'
    $output = & $gh @arguments 2>$null
    [pscustomobject]@{ Code = $LASTEXITCODE; Output = $output }
}

$exe = Join-Path $root 'Radiance-zh-CN.exe'
if (!(Test-Path -LiteralPath $exe)) { throw "缺少待发布文件：$exe" }
$hash = (Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash
$extras = @('一键上传GitHub.cmd','发布中文版.ps1','中文版说明.md')
$files = @(Run git @('-c','core.quotepath=false','ls-files','--cached')) + $extras
$files = @($files | Sort-Object -Unique | Where-Object { $_ -ne 'Radiance-zh-CN.exe' -and (Test-Path -LiteralPath (Join-Path $root $_) -PathType Leaf) })
if (!($files -contains 'LICENSE') -or !($files -contains 'src/ui/Fonts.cpp')) { throw '请在完整的 Radiance 中文版源码目录运行。' }
$tmp = Join-Path ([IO.Path]::GetTempPath()) ('radiance-publish-' + [guid]::NewGuid())
New-Item -ItemType Directory -Path $tmp | Out-Null
try {
    $env:PYTHONUTF8 = '1'
    if (!$CheckOnly) {
        $gh = (Get-Command gh -ErrorAction SilentlyContinue).Source
        if (!$gh) { $gh = Join-Path $env:ProgramFiles 'GitHub CLI\gh.exe' }
        if (!(Test-Path -LiteralPath $gh)) {
            Write-Host '首次发布需要 GitHub CLI，正在通过 winget 安装。'
            Run winget @('install','--id','GitHub.cli','--exact','--source','winget','--accept-package-agreements','--accept-source-agreements')
            if (!(Test-Path -LiteralPath $gh)) { throw '安装后请重新打开此脚本。' }
        }
        $auth = ProbeGh @('auth','status','--hostname','github.com')
        if ($auth.Code -ne 0) {
            Write-Host '请按终端提示在浏览器登录 GitHub 并授权，完成后发布将自动继续。'
            Run $gh @('auth','login','--hostname','github.com','--web','--git-protocol','https') }
        $owner = Run $gh @('api','user','--jq','.login')
        $repo = "$owner/Radiance-zh-CN"
        $marker = 'Radiance v1.0.0 简体中文社区版'
        $meta = ProbeGh @('api', "repos/$repo")
        if ($meta.Code -ne 0) {
            Run $gh @('repo','create',$repo,'--private','--description',$marker)
        } elseif (($meta.Output | ConvertFrom-Json).description -cne $marker) { throw "同名仓库 $repo 已存在且不是本脚本创建的发布仓库。已停止。" }
        Write-Host "发布目标：https://github.com/$repo"
        Run $gh @('repo','clone',$repo,$tmp,'--','--depth','1')
    }
    foreach ($name in $files) {
        $dest = Join-Path $tmp $name
        [IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($dest)) | Out-Null
        [IO.File]::Copy((Join-Path $root $name),$dest,$true)
    }
    if ($CheckOnly) { Write-Host "本地检查通过：$($files.Count) 个项目文件，中文版 EXE 的 SHA-256 为 $hash"; return }
    Set-Location -LiteralPath $tmp
    Run git @('add','--all')
    & git diff --cached --quiet
    if ($LASTEXITCODE -eq 1) {
        Run git @('-c',"user.name=$owner",'-c',"user.email=$owner@users.noreply.github.com",'commit','-m','更新 Radiance 简体中文版')
    } elseif ($LASTEXITCODE) { throw '检查提交内容失败。' }
    $branch = Run git @('branch','--show-current')
    $helper = '!' + "'" + $gh.Replace('\','/') + "'" + ' auth git-credential'
    Run git @('-c','http.postBuffer=134217728','-c','credential.helper=','-c',"credential.helper=$helper",'push','origin',"HEAD:refs/heads/$branch")
    $sha = Run git @('rev-parse','HEAD')
    $tag = 'v1.0.0-zh.' + $sha.Substring(0,8) + '.' + $hash.Substring(0,8).ToLowerInvariant()
    $release = ProbeGh @('release','view',$tag,'--repo',$repo)
    if ($release.Code -ne 0) {
        Run $gh @('release','create',$tag,$exe,'--repo',$repo,'--target',$sha,'--title','Radiance 1.0.0 简体中文版','--notes',"下载 Radiance-zh-CN.exe 即可使用。SHA-256: $hash")
    } else {
        Run $gh @('release','upload',$tag,$exe,'--repo',$repo,'--clobber')
    }
    Write-Host "发布完成：https://github.com/$repo/releases/tag/$tag"
} finally {
    Set-Location -LiteralPath $root
    $parent = [IO.Path]::GetFullPath([IO.Path]::GetTempPath()).TrimEnd('\')
    if ((Split-Path $tmp -Parent) -eq $parent -and (Split-Path $tmp -Leaf) -match '^radiance-publish-[0-9a-f-]{36}$') {
        Remove-Item -Recurse -Force -LiteralPath $tmp
    }
}
