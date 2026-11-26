# SatnogsCommsManager import

Imported from `fprime-satnogs-comms-reference` commit
`ef12c73c352c7e40512f4ec3ac8ba903e12b6fef`, component directory
`FprimeSatnogsCommsReference/Components/SatnogsCommsManager`.
The user validated the reference SPI/SDR/Yamcs loop; N2 integration remains to
be verified. `SatnogsSpiProtocol.hpp` is copied unchanged from that source.

This slice registers a component library only. No N2 instance, SPI device open,
scheduler connection, or transport selection is added. CDR TCP remains selected
by its existing build option.

## Compatibility changes

- Include paths use N2's `Components/` root; the `SatnogsComms` namespace stays.
- The reference's Space Packet bench limits (6-byte header, 7–134-byte packet)
  are component-local constants rather than additions to every N2 ComCfg.
- Frame mode checks the deployment's 1024-byte TM size when enabled before task
  startup, allowing the library to compile under the legacy 128-byte TM profile.

## Contract for the next integration slice

Use the reference topology's framing connections, including transmit buffer
return, receive allocation/deallocation and `comStatusOut` flow control. Wire
`drvWriteRead` to `Drv.LinuxSpiDriver`; the reference uses bus 0, CE1, mode 0,
1 MHz. Call `configureFrameTransport(true)` before starting tasks, then
`notifyReady()` after startup. Schedule `drvRead` at the validated 1 Hz rate.
Call `cleanup()` after tasks stop to return any retained transmit buffer.

SPI v1 exchanges exactly 1028 bytes (4-byte envelope plus up to 1024 bytes).
Each service tick sends one pending TM frame or an empty poll and may receive a
TC frame. The 20 ms turnaround guard and lack of acknowledgments/retries are
preserved; ready indicates buffer capacity, not delivery. Keep the Teensy/PDU
UART path separate from this transport.
