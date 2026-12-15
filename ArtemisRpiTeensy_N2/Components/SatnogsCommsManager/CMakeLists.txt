register_fprime_library(
    AUTOCODER_INPUTS
        "${CMAKE_CURRENT_LIST_DIR}/SatnogsCommsManager.fpp"
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/SatnogsCommsManager.cpp"
    DEPENDS
        Svc_Ccsds_Types
)
