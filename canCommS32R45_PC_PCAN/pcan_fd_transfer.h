#pragma once

#include <cstdint>
#include <cstdio>

extern "C" {
#include "PCANBasic.h"
}

class PcanFdTransfer
{
public:
    struct Config
    {
        // 최대속도 기본값: Nominal 1Mbps / Data 8Mbps (80MHz 기준)
        const char* bitrate_fd =
            "f_clock_mhz=80, "
            "nom_brp=1, nom_tseg1=63, nom_tseg2=16, nom_sjw=16, "
            "data_brp=1, data_tseg1=7, data_tseg2=2, data_sjw=2";

        TPCANHandle handle = PCAN_USBBUS1;

        uint32_t tx_id = 0x7EB;  // PC -> S32R45
        uint8_t  tx_len = 64;    // 최대 payload
        bool     brs_on = true;
        bool     print_rx = true;

        // TX payload 앞 4바이트(예: HI CMD)
        uint8_t tx_prefix4[4] = {0x10, 0xFF, 0x04, 0xEB};

        // 루프 딜레이(us)
        int loop_sleep_us = 1000;
    };

    explicit PcanFdTransfer(const Config& cfg);
    ~PcanFdTransfer();

    bool init();
    void shutdown();

    bool send_once();
    void drain_rx();

    // 필요 시 외부에서 TX payload 수정
    void set_tx_id(uint32_t id);
    void set_tx_payload(const uint8_t* data, uint8_t len);

private:
    static uint8_t len_to_dlc(uint8_t len);
    static uint8_t dlc_to_len(uint8_t dlc);

    static void print_pcan_err(const char* tag, TPCANStatus st);
    static void print_rx_frame(const TPCANMsgFD& rx, TPCANTimestampFD ts);

private:
    Config cfg_{};
    bool initialized_{false};
    TPCANMsgFD tx_{};
};