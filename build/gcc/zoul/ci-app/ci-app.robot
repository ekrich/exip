*** Settings ***
Suite Setup                   Setup
Suite Teardown                Teardown
Test Setup                    Reset Emulation
Test Teardown                 Test Teardown
Resource                      ${RENODEKEYWORDS}

*** Variables ***
${UART}                       sysbus.uart0

*** Test Cases ***
Should Encode The Exipe Message
    Execute Command           mach create "node"
    Execute Command           using sysbus
    Execute Command           machine LoadPlatformDescription @platforms/cpus/cc2538.repl
    Execute Command           machine PyDevFromFile @scripts/pydev/rolling-bit.py 0x400D2004 0x4 True "sysctrl"
    Execute Command           sysbus LoadBinary @https://dl.antmicro.com/projects/renode/cc2538_rom_dump.bin-s_524288-0c196cdc21b5397f82e0ff42b206d1cc4b6d7522 0x0
    Execute Command           sysbus LoadELF @${CURDIR}/build/zoul/remote-revb/ci-app.zoul
    Execute Command           cpu VectorTableOffset `sysbus GetSymbolAddress "vectors"`
    Create Terminal Tester    ${UART}
    Start Emulation
    ${encode}=                Wait For Line On Uart     EXIP encode: error 0, (\\d+) bytes    treatAsRegex=true    timeout=60
    Log To Console            ${encode}[line]
    ${heap}=                  Wait For Line On Uart     EXIP heap: peak (\\d+) of (\\d+) bytes    treatAsRegex=true    timeout=10
    Log To Console            ${heap}[line]
