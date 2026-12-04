# ProgMate USB Command Protocol

The command parser is transport-independent. A CDC RX callback can pass received
bytes to `USB_Command_Feed()`; the dispatch callback maps validated commands
to application operations; the transmit callback must synchronously copy or
queue the encoded response because the parser reuses its frame workspace.

## Frame format

All multi-byte fields are little-endian.

| Offset | Size | Meaning |
|---:|---:|---|
| 0 | 1 | SOF `0xA5` |
| 1 | 1 | SOF `0x5A` |
| 2 | 1 | Protocol version (`1`) |
| 3 | 1 | Sequence number |
| 4 | 1 | Opcode; response sets bit 7 |
| 5 | 2 | Payload length |
| 7 | N | Payload |
| 7+N | 2 | CRC-16/CCITT-FALSE, little-endian |

CRC parameters: polynomial `0x1021`, initial value `0xFFFF`, no reflection,
xor-out `0x0000`. CRC covers version through the final payload byte.

Maximum payload is 256 bytes. A response payload starts with one
`USB_CommandStatus_t` byte, followed by command-specific response data.

## Application dispatch

`usb_command_app.c` implements the initial non-destructive application commands.
The caller supplies firmware version components to `USB_CommandApp_Init()`.
A target-info provider is optional and must return data only after a successful
live target identity read. No target identity is fabricated by this module.

### INFO (0x01)

Request data length: 0 bytes.

Response data (17 bytes, after the status byte):

| Offset | Size | Meaning |
|---:|---:|---|
| 0 | 4 | ASCII `PM01` |
| 4 | 1 | Protocol version |
| 5 | 4 | Firmware major version |
| 9 | 4 | Firmware minor version |
| 13 | 4 | Firmware build number |

### TARGET_INFO (0x02)

Request data length: 0 bytes.

Response data (38 bytes, after the status byte):

| Offset | Size | Meaning |
|---:|---:|---|
| 0 | 2 | Target vendor ID |
| 2 | 2 | Target family ID |
| 4 | 2 | Flash algorithm ID |
| 6 | 4 | SW-DP IDCODE |
| 10 | 4 | Cortex-M CPUID |
| 14 | 4 | DBGMCU IDCODE |
| 18 | 4 | Normalized device ID |
| 22 | 4 | Revision ID |
| 26 | 4 | Runtime Flash size in bytes |
| 30 | 4 | SRAM start address |
| 34 | 4 | Runtime SRAM size in bytes |

All fields in these response tables are little-endian. If no target provider is
configured, TARGET_INFO returns `NOT_READY`.

## Initial command identifiers

| Opcode | Command | Intended responsibility |
|---:|---|---|
| `0x01` | INFO | Programmer firmware/protocol information |
| `0x02` | TARGET_INFO | Read connected target identity |
| `0x10` | ERASE | Erase a validated target region |
| `0x11` | PROGRAM | Program a validated firmware package |
| `0x12` | VERIFY | Verify target contents against a package |
| `0x13` | RESET_TARGET | Reset and run the target |

The remaining operation commands are not implemented by the application
dispatcher yet. The dispatcher must not call target Flash operations until
target validation and package checks have succeeded. The SWD operation adapter
and physical USB backend are separate integration steps.


## SWD-backed TARGET_INFO provider

`usb_command_swd_target.c` supplies a hardware-facing provider for the
application dispatcher. Initialize it with the `Target_Flash_t` descriptor
selected from the package metadata via `Target_Registry_Find()`, then pass
`USB_CommandSwdTargetInfo_Provide` and the provider context to
`USB_CommandApp_Init()`.

For each TARGET_INFO request the provider initializes/connects SWD, reads
DPIDR, requests debug/system power, initializes MEM-AP, and calls the selected
driver's `read_identity()`. It publishes identity fields only when all steps
succeed and the driver's DPIDR matches the initial connection read. Missing
target selection returns `NOT_READY`; SWD/identity failures return
`OPERATION_FAILED`.

The provider does not guess the target family and does not choose a flash
algorithm from live identity. The package metadata remains the source of
driver selection. The board firmware must initialize the SWD PHY hardware and
must bind this provider when it constructs the USB command application.
