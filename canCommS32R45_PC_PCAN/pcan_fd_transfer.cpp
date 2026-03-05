#include "pcan_fd_transfer.h"

#include <cstring>
#include <unistd.h>

PcanFdTransfer::PcanFdTransfer(const Config& cfg) : cfg_(cfg)
{
    std::memset(&tx_, 0, sizeof(tx_));

    // 기본 TX 메시지 구성
    tx_.ID = cfg_.tx_id;
    tx_.MSGTYPE = PCAN_MESSAGE_STANDARD | PCAN_MESSAGE_FD;
    if (cfg_.brs_on) tx_.MSGTYPE |= PCAN_MESSAGE_BRS;

    const uint8_t len = (cfg_.tx_len > 64) ? 64 : cfg_.tx_len;
    tx_.DLC = len_to_dlc(len);

    // prefix 4바이트 + 나머지 0.. 패턴
    std::memcpy(tx_.DATA, cfg_.tx_prefix4, 4);
    for (int i = 4; i < len; ++i) tx_.DATA[i] = static_cast<uint8_t>(i);
}

PcanFdTransfer::~PcanFdTransfer()
{
    shutdown();
}

bool PcanFdTransfer::init()
{
    if (initialized_) return true;

    TPCANStatus st = CAN_InitializeFD(cfg_.handle, (TPCANBitrateFD)cfg_.bitrate_fd);
    if (st != PCAN_ERROR_OK)
    {
        print_pcan_err("CAN_InitializeFD failed", st);
        return false;
    }

    initialized_ = true;
    std::printf("PCAN-USB FD init OK (MAX: 1M/8M, 80MHz)\n");
    return true;
}

void PcanFdTransfer::shutdown()
{
    if (!initialized_) return;
    CAN_Uninitialize(cfg_.handle);
    initialized_ = false;
}

bool PcanFdTransfer::send_once()
{
    if (!initialized_) return false;

    TPCANStatus st = CAN_WriteFD(cfg_.handle, &tx_);
    if (st != PCAN_ERROR_OK)
    {
        print_pcan_err("[TX] CAN_WriteFD failed", st);
        return false;
    }
    return true;
}

void PcanFdTransfer::drain_rx()
{
    if (!initialized_) return;

    while (true)
    {
        TPCANMsgFD rx{};
        TPCANTimestampFD ts = 0;

        TPCANStatus st = CAN_ReadFD(cfg_.handle, &rx, &ts);
        if (st == PCAN_ERROR_QRCVEMPTY) break;

        if (st != PCAN_ERROR_OK)
        {
            print_pcan_err("[RX] CAN_ReadFD", st);
            continue;
        }

        if (cfg_.print_rx)
        {
            print_rx_frame(rx, ts);
        }
    }
}

void PcanFdTransfer::set_tx_id(uint32_t id)
{
    tx_.ID = id;
}

void PcanFdTransfer::set_tx_payload(const uint8_t* data, uint8_t len)
{
    if (!data) return;
    if (len > 64) len = 64;

    tx_.DLC = len_to_dlc(len);
    std::memset(tx_.DATA, 0, sizeof(tx_.DATA));
    std::memcpy(tx_.DATA, data, len);
}

uint8_t PcanFdTransfer::len_to_dlc(uint8_t len)
{
    if (len <= 8)  return len;
    if (len <= 12) return 9;
    if (len <= 16) return 10;
    if (len <= 20) return 11;
    if (len <= 24) return 12;
    if (len <= 32) return 13;
    if (len <= 48) return 14;
    return 15; // <=64
}

uint8_t PcanFdTransfer::dlc_to_len(uint8_t dlc)
{
    static const uint8_t map[16] = {0,1,2,3,4,5,6,7,8,12,16,20,24,32,48,64};
    return (dlc < 16) ? map[dlc] : 0;
}

void PcanFdTransfer::print_pcan_err(const char* tag, TPCANStatus st)
{
    char err[256] = {0};
    CAN_GetErrorText(st, 0, err);
    std::printf("%s: %s (0x%X)\n", tag, err, (unsigned)st);
}

void PcanFdTransfer::print_rx_frame(const TPCANMsgFD& rx, TPCANTimestampFD ts)
{
    // Status 프레임
    if (rx.MSGTYPE & PCAN_MESSAGE_STATUS)
    {
        uint32_t ec = ((uint32_t)rx.DATA[0] << 24) |
                      ((uint32_t)rx.DATA[1] << 16) |
                      ((uint32_t)rx.DATA[2] <<  8) |
                      ((uint32_t)rx.DATA[3] <<  0);

        char err[256] = {0};
        CAN_GetErrorText((TPCANStatus)ec, 0, err);
        std::printf("[RX:STATUS %.6f] %s (0x%08X)\n", (double)ts / 1000000.0, err, ec);
        return;
    }

    const uint8_t len = dlc_to_len(rx.DLC);

    std::printf("[RX %.6f] ID=0x%03X LEN=%u DLC=%u FLAGS=0x%02X DATA=",
                (double)ts / 1000000.0,
                (unsigned)rx.ID,
                (unsigned)len,
                (unsigned)rx.DLC,
                (unsigned)rx.MSGTYPE);

    for (uint8_t i = 0; i < len; ++i) std::printf("%02X ", rx.DATA[i]);
    std::printf("\n");
}