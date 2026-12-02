$ErrorActionPreference = "Stop"

$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$output = Join-Path $PSScriptRoot "bin"
New-Item -ItemType Directory -Force -Path $output | Out-Null

$tests = @(
    @("test_protocol", "app_protocol.c"),
    @("test_protocol_reset", "app_protocol.c"),
    @("test_clock", "app_clock.c"),
    @("test_uart_queue", "app_uart.c"),
    @("test_button_logic", "app_buttons_logic.c"),
    @("test_dht11_decode", "dht11_decode.c"),
    @("test_dht11_state", "dht11_state.c"),
    @("test_display_format", "app_display_format.c"),
    @("test_telemetry_format", "app_telemetry.c")
)

foreach ($test in $tests) {
    $name = $test[0]
    $source = $test[1]
    $exe = Join-Path $output "$name.exe"
    & gcc -std=c99 -Wall -Wextra -Werror `
        "-I$(Join-Path $root 'Core\Inc')" `
        (Join-Path $PSScriptRoot "$name.c") `
        (Join-Path $root "Core\Src\$source") `
        -o $exe
    if ($LASTEXITCODE -ne 0) {
        throw "$name failed to compile"
    }
    & $exe
    if ($LASTEXITCODE -ne 0) {
        throw "$name failed"
    }
}
