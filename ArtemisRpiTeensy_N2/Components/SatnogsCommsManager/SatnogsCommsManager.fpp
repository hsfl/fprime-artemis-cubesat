module SatnogsComms {
    @ Svc.Com adapter for SatNOGS-COMMS radio board on SPI
    active component SatnogsCommsManager {

        # Upstream ports from/to CCSDS SpacePacketFramer
        async input port dataIn: Svc.ComDataWithContext 
        output port dataOut: Svc.ComDataWithContext
        sync input port dataReturnIn: Svc.ComDataWithContext
        output port bufferAllocate: Fw.BufferGet
        output port bufferDeallocate: Fw.BufferSend
        output port dataReturnOut: Svc.ComDataWithContext
        output port comStatusOut: Fw.SuccessCondition

        # Downstream ports to/from radio driver
        output port drvWriteRead: Drv.SpiWriteRead
        @ Service one full-duplex exchange: a queued frame, or an empty receive poll
        async input port drvRead: Svc.Sched drop

        # events
        event InvalidSpiEnvelope(
            reason: string size 80,
            rxHeader: U32,
            payloadBytes: U32,
            expectedBytes: U32,
            txType: U8,
            frameMode: bool
        ) severity warning high \
            format "SPI RX invalid: {}; hdr=0x{x}, len={}, expected={}, tx={}, frames={}"
        event FrameSent(bytes: U32) severity activity low format "Sent TM frame: {} bytes"
        event FrameReceived(bytes: U32) severity activity low format "Received TC frame: {} bytes"

        event NoReceiveBufferAvailable() severity warning high \
            format "No buffer available for received SPI packet"

        event PacketSent(bytes: U32, apid: U16) severity activity low \
            format "Sent packet of size {} bytes, APID {}"

        event PacketWriteReadFailed(status: Drv.SpiStatus) severity warning high \
            format "SPI write/read failed: {}"

        event InvalidPacketSize(bytes: U32) severity warning high \
            format "Invalid packet size: {} bytes"

        event PacketReceived(bytes: U32, apid: U16) severity activity low \
            format "Received packet of size {} bytes, APID {}"


        ###############################################################################
        # Standard AC Ports: Required for Channels, Events, Commands, and Parameters  #
        ###############################################################################
        @ Port for requesting the current time
        time get port timeCaller

        @ Enables command handling
        import Fw.Command

        @ Enables event handling
        import Fw.Event

        @ Enables telemetry channels handling
        import Fw.Channel

        @ Port to return the value of a parameter
        param get port prmGetOut

        @Port to set the value of a parameter
        param set port prmSetOut

    }
}
