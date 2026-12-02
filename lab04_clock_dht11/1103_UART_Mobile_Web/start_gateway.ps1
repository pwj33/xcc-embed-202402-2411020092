param(
    [string]$SerialPort = "COM6",
    [string]$BindAddress = "0.0.0.0",
    [int]$HttpPort = 8765
)

Set-Location -LiteralPath $PSScriptRoot
& py -3.12 -m gateway.app `
    --port $SerialPort `
    --bind $BindAddress `
    --http-port $HttpPort
