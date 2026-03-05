  // pcan_fd_test.cpp (MAX SPEED: 1Mbps/8Mbps, 64B FD+BRS)
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <stdint.h>

extern "C" {
#include "PCANBasic.h"
}

static uint8_t len_to_dlc(uint8_t len)
{
    if (len <= 8)  return len;
    if (len <= 12) return 9;
    if (len <= 16) return 10;
    if (len <= 20) return 11;
    if (len <= 24) return 12;
    if (len <= 32) return 13;
    if (len <= 48) return 14;
    return 15;  // <= 64
}

static uint8_t dlc_to_len(uint8_t dlc)
{
    static const uint8_t map[16] = {0,1,2,3,4,5,6,7,8,12,16,20,24,32,48,64};
    return (dlc < 16) ? map[dlc]: 0;
}

static void print_rx_pcanfd(const TPCANMsgFD& rx, const TPCANTimestampFD ts)
{
      // Status 프레임은 별도 처리 권장
    if (rx.MSGTYPE & PCAN_MESSAGE_STATUS) {
        uint32_t ec = ((uint32_t)rx.DATA[0] << 24) |
                      ((uint32_t)rx.DATA[1] << 16) |
                      ((uint32_t)rx.DATA[2] <<  8) |
                      ((uint32_t)rx.DATA[3] <<  0);
        char err[256] = {0};
        CAN_GetErrorText((TPCANStatus)ec, 0, err);
        printf("[RX:STATUS %.6f] %s (0x%08X)\n", (double)ts / 1000000.0, err, ec);
        return;
    }

    const uint8_t len = dlc_to_len(rx.DLC);

    printf("[RX %.6f] ID=0x%03X LEN=%u DLC=%u FLAGS=0x%02X DATA=",
           (double)ts / 1000000.0,
           (unsigned)rx.ID,
           (unsigned)len,
           (unsigned)rx.DLC,
           (unsigned)rx.MSGTYPE);

    for (uint8_t i = 0; i < len; i++) {
        printf("%02X ", rx.DATA[i]);
    }
    printf("\n");
}

static void print_pcan_err(const char* tag, TPCANStatus st)
{
    char err[256] = {0};
    CAN_GetErrorText(st, 0, err);
    printf("%s: %s (0x%X)\n", tag, err, (unsigned)st);
}

static void dump_status_frame(const TPCANMsgFD& m)
{
      // Status 메시지는 Data[0..3]가 에러 코드인 경우가 흔합니다.
    uint32_t ec = ((uint32_t)m.DATA[0] << 24) |
                  ((uint32_t)m.DATA[1] << 16) |
                  ((uint32_t)m.DATA[2] <<  8) |
                  ((uint32_t)m.DATA[3] <<  0);

    print_pcan_err("[RX:STATUS]", (TPCANStatus)ec);
}

int main()
{
    const TPCANHandle handle = PCAN_USBBUS1;

      // ===== 최대 속도 설정 (80MHz 기준) =====
      // Nominal 1Mbps: total_tq = 80 => 1 + tseg1 + tseg2 = 80
      //   sample point 80% => (1+tseg1)=64 => tseg1=63, tseg2=16
      // Data 8Mbps: total_tq = 10 => 1 + tseg1 + tseg2 = 10
      //   sample point 80% => (1+tseg1)=8 => tseg1=7, tseg2=2
    const char* bitrateFD = 
        "f_clock_mhz=80, "
        "nom_brp=1, nom_tseg1=63, nom_tseg2=16, nom_sjw=16, "
        "data_brp=1, data_tseg1=7, data_tseg2=2, data_sjw=2";

    TPCANStatus st = CAN_InitializeFD(handle, (TPCANBitrateFD)bitrateFD);
    if (st != PCAN_ERROR_OK) {
        print_pcan_err("CAN_InitializeFD failed", st);
        return 1;
    }
    printf("PCAN-USB FD init OK (1M/8M, 80MHz)\n");

                                          // ---- TX: 64B FD+BRS ----
    const uint32_t TX_ID_TO_S32 = 0x7EB;  // 기존 그대로 사용
    const uint8_t  HI_CMD[4] = {0x10, 0xFF, 0x04, 0xEB};

    TPCANMsgFD tx;
    memset(&tx, 0, sizeof(tx));
    tx.ID      = TX_ID_TO_S32;
    tx.MSGTYPE = PCAN_MESSAGE_STANDARD | PCAN_MESSAGE_FD | PCAN_MESSAGE_BRS;

    const uint8_t tx_len = 64;
          tx.DLC         = len_to_dlc(tx_len);  // 64B => DLC=15

    memcpy(tx.DATA, HI_CMD, 4);
    for (int i = 4; i < tx_len; i++) tx.DATA[i] = (uint8_t)i;

    printf("Start MAX-speed loop (Ctrl+C to exit)\n");

    while (1)
    {
          // ---- TX (최대 속도 테스트면 sleep 줄이거나 제거 가능) ----
        st = CAN_WriteFD(handle, &tx);
        if (st != PCAN_ERROR_OK) {
            print_pcan_err("[TX] CAN_WriteFD failed", st);
        }

          // ---- RX drain ----
        while (1) {
            TPCANMsgFD rx;
            TPCANTimestampFD ts = 0;

            st = CAN_ReadFD(handle, &rx, &ts);
            if (st == PCAN_ERROR_QRCVEMPTY) break;
            if (st == PCAN_ERROR_OK) 
            {
                print_rx_pcanfd(rx, ts);
            } 
            else
            {
                print_pcan_err("[RX] CAN_ReadFD", st);
            }

            if (rx.MSGTYPE & PCAN_MESSAGE_STATUS) {
                dump_status_frame(rx);
                continue;
            }

            const uint8_t rx_len = dlc_to_len(rx.DLC);
            // 속도 목적이면 출력 최소화 권장
            printf("[RX] ID=0x%03X LEN=%u Flags=0x%02X\n",
                   (unsigned)rx.ID, rx_len, (unsigned)rx.MSGTYPE);
        }

        // 최대 처리량 측정 시 0~1000us로 줄여보세요
        usleep(1000);
    }

    CAN_Uninitialize(handle);
    return 0;
}