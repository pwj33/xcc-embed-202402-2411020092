param(
    [string]$BindAddress = "127.0.0.1",
    [int]$HttpPort = 8766
)

Set-Location -LiteralPath $PSScriptRoot
& py -3.12 -m gateway.app `
    --simulate `
    --bind $BindAddress `
    --http-port $HttpPort
