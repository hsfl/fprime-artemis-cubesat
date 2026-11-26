// ======================================================================
// \title  SatnogsCommsManager.cpp
// \author samanthamallari
// \brief  cpp file for SatnogsCommsManager component implementation class
// ======================================================================

#include "Components/SatnogsCommsManager/SatnogsCommsManager.hpp"
#include "config/FppConstantsAc.hpp"
#include <cstring>
#include <algorithm>
namespace SatnogsComms {
namespace {
// Guard against scheduler messages that arrive together after a scheduling delay.
constexpr std::chrono::milliseconds MIN_SPI_TURNAROUND(20);
// Reference bench packet limits; these do not override deployment ComCfg.
constexpr FwSizeType SPACE_PACKET_HEADER_SIZE = 6;
constexpr FwSizeType MIN_PACKET_SIZE = SPACE_PACKET_HEADER_SIZE + 1;
constexpr FwSizeType MAX_PACKET_SIZE = SPACE_PACKET_HEADER_SIZE + 128;
}


// ----------------------------------------------------------------------
// Component construction and destruction
// ----------------------------------------------------------------------

SatnogsCommsManager ::SatnogsCommsManager(const char* const compName) : SatnogsCommsManagerComponentBase(compName) {}

SatnogsCommsManager ::~SatnogsCommsManager() {}

// ----------------------------------------------------------------------
// Handler implementations for typed input ports
// ----------------------------------------------------------------------

void SatnogsCommsManager::configureFrameTransport(bool enabled) {
    // Other N2 profiles can compile this library with smaller TM frames.
    // The validated full-frame SPI endpoint requires exactly 1024 bytes.
    FW_ASSERT(!enabled || ComCfg::TmFrameFixedSize == SpiProtocol::MAX_DATA_SIZE);
    this->m_frameTransport = enabled;
}

void SatnogsCommsManager::notifyReady() {
    Fw::Success ready = Fw::Success::SUCCESS;
    this->comStatusOut_out(0, ready);
}

// Only the scheduler service calls this function, on the active thread.
void SatnogsCommsManager::transact(Fw::Buffer* data) {
    U8 writeBuffer[SpiProtocol::TRANSACTION_SIZE] = {};
    U8 readBuffer[SpiProtocol::TRANSACTION_SIZE] = {};
    const auto msg_type = !data ? SpiProtocol::MessageType::NONE :
        (this->m_frameTransport ? SpiProtocol::MessageType::TM_FRAME : SpiProtocol::MessageType::SPACE_PACKET);
    const FwSizeType size = data ? data->getSize() : 0;
    if (data && (!data->isValid() ||
        (this->m_frameTransport ? size != ComCfg::TmFrameFixedSize :
         (size < MIN_PACKET_SIZE || size > MAX_PACKET_SIZE)))) {
        this->log_WARNING_HI_InvalidPacketSize(static_cast<U32>(size));
        return;
    }
    if (!SpiProtocol::encode(writeBuffer, sizeof(writeBuffer), msg_type,
                            data ? data->getData() : nullptr, size)) {
        this->log_WARNING_HI_InvalidPacketSize(static_cast<U32>(size));
        return;
    }
    Drv::SpiStatus status = Drv::SpiStatus::SPI_OTHER_ERR;
    if (this->isConnected_drvWriteRead_OutputPort(0)) {
        Fw::Buffer tx(writeBuffer, sizeof(writeBuffer));
        Fw::Buffer rx(readBuffer, sizeof(readBuffer));
        status = this->drvWriteRead_out(0, tx, rx);
    }
    if (status != Drv::SpiStatus::SPI_OK) {
        this->log_WARNING_HI_PacketWriteReadFailed(status);
        return;
    }
    if (data) {
        if (this->m_frameTransport) {
            // this->log_ACTIVITY_LO_FrameSent(static_cast<U32>(size));
        } else {
            // for bench testing using raw space packets, log the APID of the sent packet
            const U8* bytes = data->getData();
            const U16 apid = static_cast<U16>(((bytes[0] & 0x07) << 8) | bytes[1]);
            this->log_ACTIVITY_LO_PacketSent(static_cast<U32>(size), apid);
        }
    }
    // Preserve raw header diagnostics even when decode() rejects the envelope.
    const U32 rxHeader = (static_cast<U32>(readBuffer[0]) << 24) |
                         (static_cast<U32>(readBuffer[1]) << 16) |
                         (static_cast<U32>(readBuffer[2]) << 8) | readBuffer[3];
    const U32 encodedLength = (static_cast<U32>(readBuffer[2]) << 8) | readBuffer[3];
    const auto warnInvalid = [&](const char* reason, U32 expectedBytes) {
        this->log_WARNING_HI_InvalidSpiEnvelope(Fw::LogStringArg(reason), rxHeader,
            encodedLength, expectedBytes, static_cast<U8>(msg_type), this->m_frameTransport);
    };
    SpiProtocol::MessageType received_msg_type;
    const U8* bytes = nullptr;
    std::size_t receivedSize = 0;
    if (!SpiProtocol::decode(readBuffer, sizeof(readBuffer), received_msg_type, bytes, receivedSize)) {
        if (std::all_of(readBuffer, readBuffer + sizeof(readBuffer), [](U8 byte) { return byte == 0; })) {
            warnInvalid("All-zero RX buffer", 0);
        } else if (std::all_of(readBuffer, readBuffer + sizeof(readBuffer), [](U8 byte) { return byte == 0xFF; })) {
            warnInvalid("All-0xFF RX buffer", 0);
        } else if (readBuffer[0] != 0x53) {
            warnInvalid("Magic mismatch (want 0x53)", 0);
        } else if ((readBuffer[1] >> 4) != 1) {
            warnInvalid("Version mismatch (want 1)", 0);
        } else if ((readBuffer[1] & 0x0F) > static_cast<U8>(SpiProtocol::MessageType::TC_FRAME)) {
            warnInvalid("Unknown type (want 0..3)", 0);
        } else if ((readBuffer[1] & 0x0F) == 0) {
            warnInvalid("NONE with nonzero length", 0);
        } else if (encodedLength == 0) {
            warnInvalid("Data type with zero length", 1);
        } else if (encodedLength > SpiProtocol::MAX_DATA_SIZE) {
            warnInvalid("Payload exceeds 1024-byte limit", SpiProtocol::MAX_DATA_SIZE);
        } else {
            warnInvalid("SPI envelope decoding failed", 0);
        }
        return;
    }
    if (received_msg_type == SpiProtocol::MessageType::NONE) { return; }
    if (this->m_frameTransport) {
        if (received_msg_type != SpiProtocol::MessageType::TC_FRAME) {
            warnInvalid("Frame mode requires TC_FRAME (3)", 0);
            return;
        }
        if (receivedSize < 5) {
            warnInvalid("TC primary header truncated", 5);
            return;
        }
        // this->log_ACTIVITY_LO_FrameReceived(static_cast<U32>(receivedSize));
    } else {
        if (received_msg_type != SpiProtocol::MessageType::SPACE_PACKET) {
            warnInvalid("Bench mode requires SPACE_PACKET (1)", 0);
            return;
        }
        if (receivedSize < MIN_PACKET_SIZE) {
            warnInvalid("Space Packet below bench minimum", MIN_PACKET_SIZE);
            return;
        }
        if (receivedSize > MAX_PACKET_SIZE) {
            warnInvalid("Space Packet exceeds bench maximum", MAX_PACKET_SIZE);
            return;
        }
        const U32 packetLength = SPACE_PACKET_HEADER_SIZE +
            (static_cast<U32>(bytes[4]) << 8) + bytes[5] + 1;
        if (packetLength != receivedSize) {
            warnInvalid("Space Packet and SPI lengths differ", packetLength);
            return;
        }
        const U16 apid = static_cast<U16>(((bytes[0] & 0x07) << 8) | bytes[1]);
        if (apid == static_cast<U16>(ComCfg::Apid::SPP_IDLE_PACKET)) { return; }
        this->log_ACTIVITY_LO_PacketReceived(static_cast<U32>(receivedSize), apid);
    }
    Fw::Buffer received = this->bufferAllocate_out(0, static_cast<Fw::Buffer::SizeType>(receivedSize));
    if (!received.isValid() || received.getSize() < receivedSize) {
        this->log_WARNING_HI_NoReceiveBufferAvailable();
        if (received.isValid()) { this->bufferDeallocate_out(0, received); }
        return;
    }
    std::memcpy(received.getData(), bytes, receivedSize);
    received.setSize(static_cast<Fw::Buffer::SizeType>(receivedSize));
    ComCfg::FrameContext receivedContext;
    this->dataOut_out(0, received, receivedContext);
}

void SatnogsCommsManager::dataIn_handler(FwIndexType portNum,
                                        Fw::Buffer& data,
                                        const ComCfg::FrameContext& context) {
    // Retain ownership until the next service tick. Upstream flow control allows
    // only one outstanding frame; receiving a second would violate that contract.
    FW_ASSERT(!this->m_txPending);
    this->m_pendingData = data;
    this->m_pendingContext = context;
    this->m_txPending = true;
}

void SatnogsCommsManager::releasePending() {
    if (this->m_txPending) {
        this->m_txPending = false;
        this->dataReturnOut_out(0, this->m_pendingData, this->m_pendingContext);
        this->m_pendingData = Fw::Buffer();
    }
}

void SatnogsCommsManager::cleanup() {
    this->releasePending();
}

void SatnogsCommsManager::dataReturnIn_handler(FwIndexType portNum,
                                              Fw::Buffer& data,
                                              const ComCfg::FrameContext& context) {
    this->bufferDeallocate_out(0, data);
}

// A downlink exchange already clocks out uplink data; do not follow it with a poll.
void SatnogsCommsManager::drvRead_handler(FwIndexType portNum, U32 context) {
    if (std::chrono::steady_clock::now() < this->m_nextTransaction) {
        return;  // Coalesce closely queued ticks, preserving any pending frame.
    }
    const bool sentFrame = this->m_txPending;
    this->transact(sentFrame ? &this->m_pendingData : nullptr);
    this->m_nextTransaction = std::chrono::steady_clock::now() + MIN_SPI_TURNAROUND;
    if (sentFrame) {
        this->releasePending();
        // Ready means capacity for another frame, not acknowledged delivery.
        this->notifyReady();
    }
}

}  // namespace SatnogsComms
