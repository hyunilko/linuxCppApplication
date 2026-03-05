#include "pcan_fd_transfer.h"
#include <unistd.h>

int main()
{
    PcanFdTransfer::Config cfg;

    // 필요 시 옵션 변경 예)
    // cfg.tx_id = 0x7EB;
    // cfg.tx_len = 64;
    // cfg.loop_sleep_us = 0;   // 최대 처리량 측정 시
    // cfg.print_rx = false;    // 출력이 병목이면 false 권장

    PcanFdTransfer can(cfg);
    if (!can.init())
        return 1;

    while (1)
    {
        can.send_once();
        can.drain_rx();
        if (cfg.loop_sleep_us > 0)
            usleep(cfg.loop_sleep_us);
    }

    return 0;
}