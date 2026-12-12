// ======================================================================
// \title  ArtemisRpiTeensyDeploymentTopology.cpp
// \brief cpp file containing the topology instantiation code
//
// ======================================================================
// Provides access to autocoded functions
#include <ArtemisRpiTeensyDeployment/Top/ArtemisRpiTeensyDeploymentTopologyAc.hpp>
// Note: Uncomment when using Svc:TlmPacketizer
//#include <ArtemisRpiTeensyDeployment/Top/ArtemisRpiTeensyDeploymentPacketsAc.hpp>

// Necessary project-specified types
#include <Fw/Types/MallocAllocator.hpp>
#include <Drv/LinuxUartDriver/LinuxUartDriver.hpp>
#ifdef NEUTRON2_CDR_TCP
#include <Drv/TcpServer/TcpServerComponentImpl.hpp>
#include <Os/Task.hpp>
#include <cstdio>
#endif
#ifdef NEUTRON2_SATNOGS
#include <Drv/LinuxSpiDriver/LinuxSpiDriver.hpp>
#endif
#include <cstring>

// Public functions for use in main program are namespaced with deployment module ArtemisRpiTeensyDeployment
// This is also the namespace where the topology components are instantiated by FPP.
namespace ArtemisRpiTeensyDeployment {

// Instantiate a malloc allocator for cmdSeq buffer allocation
Fw::MallocAllocator mallocator;

// The reference topology divides the incoming clock signal (1Hz) into sub-signals: 1Hz, 1/2Hz, and 1/4Hz with 0 offset
Svc::RateGroupDriver::DividerSet rateGroupDivisorsSet{{{1, 0}, {2, 0}, {4, 0}}};

// Rate groups may supply a context token to each of the attached children whose purpose is set by the project. The
// reference topology sets each token to zero as these contexts are unused in this project.
U32 rateGroup1Context[Svc::ActiveRateGroup::CONNECTION_COUNT_MAX] = {};
U32 rateGroup2Context[Svc::ActiveRateGroup::CONNECTION_COUNT_MAX] = {};
U32 rateGroup3Context[Svc::ActiveRateGroup::CONNECTION_COUNT_MAX] = {};

enum TopologyConstants {
    COMM_PRIORITY = 34,
    // Keep UART read buffers small enough for default ComCcsds comms buffer pools.
    UART_READ_BUFFER_SIZE = 256,
};

bool useLinuxUartDriver(const char* device) {
    return (device != nullptr) && (std::strcmp(device, "/dev/null") != 0);
}

/**
 * \brief configure/setup components in project-specific way
 *
 * This is a *helper* function which configures/sets up each component requiring project specific input. This includes
 * allocating resources, passing-in arguments, etc. This function may be inlined into the topology setup function if
 * desired, but is extracted here for clarity.
 */
void configureTopology() {
    // Rate group driver needs a divisor list
    rateGroupDriver.configure(rateGroupDivisorsSet);

    // Rate groups require context arrays.
    rateGroup1.configure(rateGroup1Context, FW_NUM_ARRAY_ELEMENTS(rateGroup1Context));
    rateGroup2.configure(rateGroup2Context, FW_NUM_ARRAY_ELEMENTS(rateGroup2Context));
    rateGroup3.configure(rateGroup3Context, FW_NUM_ARRAY_ELEMENTS(rateGroup3Context));

    // Command sequencer needs to allocate memory to hold contents of command sequences
    cmdSeq.allocateBuffer(0, mallocator, 5 * 1024);
}

void setupTopology(const TopologyState& state) {
    // Autocoded initialization. Function provided by autocoder.
    initComponents(state);
    // Autocoded id setup. Function provided by autocoder.
    setBaseIds();
    // Autocoded connection wiring. Function provided by autocoder.
    connectComponents();
    // Autocoded command registration. Function provided by autocoder.
    regCommands();
    // Autocoded configuration. Function provided by autocoder.
    configComponents(state);
    if (useLinuxUartDriver(state.uartDevice)) {
        const bool opened = comDriver.open(state.uartDevice,
                                           Drv::LinuxUartDriver::BAUD_115K,
                                           Drv::LinuxUartDriver::NO_FLOW,
                                           Drv::LinuxUartDriver::PARITY_NONE,
                                           UART_READ_BUFFER_SIZE);
        FW_ASSERT(opened);
    }
#ifdef NEUTRON2_CDR_TCP
    const Drv::SocketIpStatus tcpStatus = tcpServer.configure(state.tcpListenAddress, state.tcpListenPort);
    if (tcpStatus != Drv::SOCK_SUCCESS) {
        (void)std::fprintf(stderr,
                           "CDR TCP listen setup failed at %s:%hu (status %d); server thread will retry\n",
                           state.tcpListenAddress,
                           state.tcpListenPort,
                           static_cast<int>(tcpStatus));
    }
#endif
    // Project-specific component configuration. Function provided above. May be inlined, if desired.
    configureTopology();
#ifdef NEUTRON2_SATNOGS
    satnogsCommsManager.configureFrameTransport(true);
    const bool spiOpened = satnogsSpiDriver.open(
        0, 1, Drv::SPI_FREQUENCY_1MHZ, Drv::SPI_MODE_CPOL_LOW_CPHA_LOW);
    FW_ASSERT(spiOpened);
#endif
    // Autocoded parameter file read, then parameter loading. Functions provided by autocoder.
    readParameters();
    loadParameters();
    // Autocoded task kick-off (active components). Function provided by autocoder.
    startTasks(state);
#ifdef NEUTRON2_SATNOGS
    satnogsCommsManager.notifyReady();
#endif
    // Initialize socket communication if and only if there is a valid specification
    if (useLinuxUartDriver(state.uartDevice)) {
        // UART driver uses a dedicated receive thread.
        comDriver.start(COMM_PRIORITY, Default::STACK_SIZE);
    }
#ifdef NEUTRON2_CDR_TCP
    Os::TaskString tcpTaskName("TcpServerRead");
    tcpServer.start(tcpTaskName, COMM_PRIORITY, Default::STACK_SIZE);
#endif
}

void startRateGroups(const Fw::TimeInterval& interval) {
    // The timer component drives the fundamental tick rate of the system.
    // Svc::RateGroupDriver will divide this down to the slower rate groups.
    // This call will block until the stopRateGroups() call is made.
    // For this Linux demo, that call is made from a signal handler.
    timer.startTimer(interval);
}

void stopRateGroups() {
    timer.quit();
}

void teardownTopology(const TopologyState& state) {
    // Autocoded (active component) task clean-up. Functions provided by topology autocoder.
    stopTasks(state);
    freeThreads(state);

    // Other task clean-up.
    if (useLinuxUartDriver(state.uartDevice)) {
        comDriver.quitReadThread();
        (void)comDriver.join();
    }
#ifdef NEUTRON2_CDR_TCP
    tcpServer.stop();
    (void)tcpServer.join();
#endif

#ifdef NEUTRON2_SATNOGS
    // Return the retained TM buffer while the framing stack and its pool still exist.
    satnogsCommsManager.cleanup();
#endif

    // Resource deallocation
    cmdSeq.deallocateBuffer(mallocator);

    tearDownComponents(state);
}
};  // namespace ArtemisRpiTeensyDeployment
