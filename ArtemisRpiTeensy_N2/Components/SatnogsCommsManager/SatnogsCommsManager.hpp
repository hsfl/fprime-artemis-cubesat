// ======================================================================
// \title  SatnogsCommsManager.hpp
// \author samanthamallari
// \brief  hpp file for SatnogsCommsManager component implementation class
// ======================================================================

#ifndef SatnogsComms_SatnogsCommsManager_HPP
#define SatnogsComms_SatnogsCommsManager_HPP

#include "Components/SatnogsCommsManager/SatnogsCommsManagerComponentAc.hpp"

#include "SatnogsSpiProtocol.hpp"
#include <chrono>


namespace SatnogsComms {

class SatnogsCommsManager final : public SatnogsCommsManagerComponentBase {
  public:
    // ----------------------------------------------------------------------
    // Component construction and destruction
    // ----------------------------------------------------------------------

    //! Construct SatnogsCommsManager object
    SatnogsCommsManager(const char* const compName  //!< The component name
    );

    //! Destroy SatnogsCommsManager object
    ~SatnogsCommsManager();

    //! Select TM transmit / TC receive transport before starting component tasks.
    //! Default false preserves the Space Packet test topology.
    void configureFrameTransport(bool enabled);

    //! Call once after topology configuration/task startup to release downlink.
    void notifyReady();

    //! Return any unsent frame after component tasks have stopped.
    void cleanup();

  private:
    bool m_frameTransport = false;
    bool m_txPending = false;
    Fw::Buffer m_pendingData;
    ComCfg::FrameContext m_pendingContext;
    std::chrono::steady_clock::time_point m_nextTransaction{};

    //! Return the single retained upstream buffer without clocking SPI.
    void releasePending();
    //! Perform one complete SPI exchange; nullptr sends a transport poll.
    void transact(Fw::Buffer* data);

    // ----------------------------------------------------------------------
    // Handler implementations for typed input ports
    // ----------------------------------------------------------------------

    //! Handler implementation for dataIn
    void dataIn_handler(FwIndexType portNum,  //!< The port number
                        Fw::Buffer& data,
                        const ComCfg::FrameContext& context) override;

    //! Release an allocated receive buffer returned by the upstream pipeline.
    void dataReturnIn_handler(FwIndexType portNum, Fw::Buffer& data, const ComCfg::FrameContext& context) override;

    //! Service one queued frame or an empty poll, never both
    void drvRead_handler(FwIndexType portNum,  //!< The port number
                         U32 context           //!< The call order
                         ) override;
};

}  // namespace SatnogsComms

#endif
