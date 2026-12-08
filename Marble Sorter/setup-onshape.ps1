# Registers the Onshape MCP server with Claude Code using a new API key.
# Right-click this file -> "Run with PowerShell". It asks for your keys; nothing is saved in this file.

$ErrorActionPreference = "Stop"
$python = "$HOME\onshape-mcp\venv\Scripts\python.exe"

function Done($msg) { Write-Host $msg; Read-Host "Press Enter to close"; exit }

if (-not (Get-Command claude -ErrorAction SilentlyContinue)) {
    Done "ERROR: 'claude' command not found. Install Claude Code CLI first (npm install -g @anthropic-ai/claude-code)."
}
if (-not (Test-Path $python)) {
    Done "ERROR: $python not found. Re-do the install step from marble-sorter-onshape.md (git clone + venv + pip install -e .)."
}

function Read-Secret($prompt) {
    $s = Read-Host $prompt -AsSecureString
    $b = [Runtime.InteropServices.Marshal]::SecureStringToBSTR($s)
    try { ([Runtime.InteropServices.Marshal]::PtrToStringBSTR($b)).Trim() }
    finally { [Runtime.InteropServices.Marshal]::ZeroFreeBSTR($b) }
}

$access = Read-Secret "Paste your Onshape ACCESS key (hidden), then Enter"
$secret = Read-Secret "Paste your Onshape SECRET key (hidden), then Enter"
if (-not $access -or -not $secret) { Done "ERROR: a key was empty." }

# Check the key before saving it
Write-Host "`nTesting key with Onshape..."
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
$auth = "Basic " + [Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes("${access}:${secret}"))
try {
    $me = Invoke-RestMethod "https://cad.onshape.com/api/v6/users/sessioninfo" -Headers @{ Authorization = $auth }
    Write-Host "OK - key works for: $($me.name) ($($me.email))" -ForegroundColor Green
} catch {
    Done "ERROR: Onshape rejected the key ($($_.Exception.Message)). Check you didn't swap access/secret, then run this again."
}

# Re-register the MCP server
Write-Host "`nRegistering onshape MCP server..."
$ErrorActionPreference = "Continue"
claude mcp remove onshape --scope user 2>$null | Out-Null
claude mcp add onshape --scope user -e "ONSHAPE_ACCESS_KEY=$access" -e "ONSHAPE_SECRET_KEY=$secret" -- $python -m onshape_mcp.server
if ($LASTEXITCODE -ne 0) { Done "ERROR: 'claude mcp add' failed (see message above)." }

Done "`nDone. Now fully quit the Claude app (tray icon -> Quit), reopen it, and tell Claude to try again."
