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

## Initial command identifiers

| Opcode | Command | Intended responsibility |
|---:|---|---|
| `0x01` | INFO | Programmer firmware/protocol information |
| `0x02` | TARGET_INFO | Read connected target identity and capabilities |
| `0x10` | ERASE | Erase a validated target region |
| `0x11` | PROGRAM | Program a validated firmware package |
| `0x12` | VERIFY | Verify target contents against a package |
| `0x13` | RESET_TARGET | Reset and run the target |

These identifiers define the wire protocol only. The command dispatcher must
validate command-specific payloads and must not call target flash operations
until target validation and package checks have succeeded. The SWD operation
adapter and CDC response queue are separate integration steps.
