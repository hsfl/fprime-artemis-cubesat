# SatnogsCommsManager

The default `ArtemisRpiTeensyDeployment` instantiates this manager and
`Drv.LinuxSpiDriver`. No additional SatNOGS build option is required. Existing
`NEUTRON2_CDR_TCP=ON` and `NEUTRON2_LOCAL_YAMCS=ON` selections retain their TCP
and legacy local-emulation topologies respectively.

## Verified bench status

On December 14, 2026, validated successful end-to-end telemetry (TM)
downlink and telecommand (TC) uplink through SatnogsCommsManager and the
SatNOGS-COMMS RF/ground chain with hardware in the loop. TM and file transfer reached 
the ground and TC reached the F′ deployment through the integrated path.

## Compatibility changes

- Include paths use N2's `Components/` root; the `SatnogsComms` namespace stays.
- Space Packet bench limits (6-byte header, 7–134-byte packet)
  are component-local constants rather than additions to every N2 ComCfg.
- Frame mode checks the deployment's 1024-byte TM size when enabled before task
  startup, allowing the library to compile under the legacy 128-byte TM profile.

## N2 deployment wiring

The default topology imports `ComCcsds.FramingSubtopology` and connects its
framer/accumulator directly to this manager, including transmit buffer return,
receive allocation/deallocation and `comStatusOut` flow control. The pinned N2
framework uses component ports for these connections.
`drvWriteRead` connects to `satnogsSpiDriver.SpiWriteRead`.

Startup enables frame transport and opens bus 0, CE1 (`/dev/spidev0.1`), mode 0,
1 MHz before starting tasks; an SPI-open failure asserts. `notifyReady()` runs
after task startup. `rateGroup1` services `drvRead` at 1 Hz. Shutdown calls
`cleanup()` after tasks stop and before the communications buffer pool is freed.
Stock ComCfg supplies 1024-byte TM frames; the existing LocalYamcsConfig supplies
512-byte F Prime packet capacity. Receive pools are 2048/3000 bytes.

The UART driver and mux retain PDU RPC on channel 2. CommsApp and
PayloadDownlinkApp retain their storage request, transfer-status, mission-mode,
health and scheduler connections. The legacy RFM23 driver is not instantiated.
A TODO in the topology records the future custom PayloadDownlinkApp mission-data
route through SatNOGS. That app has no connected packet transport; an explicit
custom downlink attempt encounters its existing missing-transport error rather
than silently completing.

The two legacy automatic science-downlink commands remain rejected before
capture/token allocation in the SatNOGS profile. Stock
`FileHandling.fileDownlink.SendFile` is connected through the ComCcsds file queue
and framer to this manager's SPI path, and can send retained payload files.
It does not use PayloadDownlinkApp. Collect and wait for storage commit before
issuing SendFile with the retained product's exact source path; verify the
received file independently by size and hash.
CommsApp radio status/control is unbound pending SatNOGS support; the retained
TeensyTransportManager telemetry is not SatNOGS radio-link status.

SPI v1 exchanges exactly 1028 bytes (4-byte envelope plus up to 1024 bytes).
Each service tick sends one pending TM frame or an empty poll and may receive a
TC frame. The 20 ms turnaround guard and lack of acknowledgments/retries are
preserved; ready indicates buffer capacity, not delivery. Keep the Teensy/PDU
UART path separate from this transport.

## Build locally for Pi Zero W

macOS (Docker), from `ArtemisRpiTeensy_N2`:

```sh
./tools/docker_cross_compile_pi_zero_w.sh --local-only
```

Windows: run the same command from WSL2 with Docker Desktop integration.
The script explicitly disables the existing TCP/local options for the default
SatNOGS build, including when reusing a CDR cache. A Pi Zero W sysroot must already
exist; `--sysroot <path>` can select an existing one. This command does not deploy
or run hardware. The old `-d /dev/null` smoke test only disables UART: this
SatNOGS binary still requires a working SPI device at startup. Target deployment
and RF testing require the applicable authorized runbook.
