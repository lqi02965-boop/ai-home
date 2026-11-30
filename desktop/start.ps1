$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath $PSScriptRoot
python .\app.py
if ($LASTEXITCODE -ne 0) { Read-Host '启动失败，按回车关闭' }
