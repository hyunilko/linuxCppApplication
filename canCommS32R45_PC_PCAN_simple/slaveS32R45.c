/*==================================================================================================
*                                        INCLUDE FILES
==================================================================================================*/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <assert.h>
#include <stdint.h>
#include <pthread.h>

#include <net/if.h>
#include <sys/ioctl.h>
#include <sys/socket.h>

#include <linux/can.h>
#include <linux/can/raw.h>

#include <netinet/in.h>

// #include "util/hexdump.h"
#include "app_can.h"
#include "app_system.h"

/*==================================================================================================
*                                      DEFINES AND MACROS
==================================================================================================*/

#define CAN_EN					1

#define CAN_FD_SUPPORT			1

#define NOM_BIT_RATE            1000000   // 1Mbps
#define DATA_BIT_RATE           8000000   // 8Mbps (BRS)

#define CAN_TX_ID				0x750
#define CAN_RX_ID				0x700

#define CAN_INTERFACE_NAME 		"can0"

#define CAN_CTR_CMD_LEN     	4
#define	ACK						0xAA
/*==================================================================================================
*                          LOCAL TYPEDEFS (STRUCTURES, UNIONS, ENUMS)
==================================================================================================*/
typedef enum
{
    CAN_CMD_RESET,
    CAN_CMD_SENSOR_START,
    CAN_CMD_SENSOR_STOP,
    CAN_CMD_HI,
	/* Add here */
	CAN_CMD_MAX
}can_cmd_e;


typedef struct {
	can_cmd_e  	id;
    uint8_t     cmd[CAN_CTR_CMD_LEN];
} can_cmd_t;
/*==================================================================================================
*                                      	LOCAL VARIABLES
==================================================================================================*/
static int can_sock;
static uint32_t can_id;

const canid_t can_filter_id[] =
{
		CAN_RX_ID
		/* ADD ID */
};


static const can_cmd_t can_cmd[CAN_CMD_MAX] = {
    { CAN_CMD_RESET,       			{0x10, 0x11, 0x01, 0x00} },
    { CAN_CMD_SENSOR_START,    		{0x10, 0x11, 0x02, 0x03} },
    { CAN_CMD_SENSOR_STOP,  		{0x10, 0x11, 0x03, 0x02} },
    { CAN_CMD_HI,					{0x10, 0xFF, 0x04, 0xEB} }
};
/*==================================================================================================
*                                 		GLOBAL VARIABLES
==================================================================================================*/

/*==================================================================================================
*                                  	LOCAL FUNCTION PROTOTYPES
==================================================================================================*/
static void set_filter_id();
/*==================================================================================================
*                                    	LOCAL FUNCTIONS
==================================================================================================*/
/**
  @fn static void set_filter_id()

  @brief sets IDs that needs to be listen to

  @remark Internal use only.
*/
static void set_filter_id()
{
	int ret;
	struct can_filter rfilter[sizeof(can_filter_id)/sizeof(canid_t)];

	/* CAN ID based on IP to support multiple sensors */
	can_id = htonl(eeprom.config_s.ip_addr);

	for(uint8_t idx = 0 ; idx < sizeof(can_filter_id)/sizeof(canid_t) ; idx++)
	{
		rfilter[idx].can_id  	= CAN_RX_ID + (uint8_t)can_id;
		rfilter[idx].can_mask 	= CAN_SFF_MASK;
	}

	ret = setsockopt(can_sock, SOL_CAN_RAW, CAN_RAW_FILTER, &rfilter, sizeof(rfilter));
	if(ret < 0){
		perror("setsockopt: ");
	}

}
/**
  @fn static void sendAck()

  @brief send ACK back with the received cmd and sensor ID appended by ACK

  @remark Internal use only.
*/
static void sendAck(can_cmd_e cmd)
{
	uint8_t len = CAN_CTR_CMD_LEN + 4;

    uint8_t txbuffer[len];
    memset(txbuffer, 0, len);
    uint8_t * p_buff = txbuffer;
    memcpy(p_buff, can_cmd[cmd].cmd, CAN_CTR_CMD_LEN);
    p_buff += CAN_CTR_CMD_LEN;
    memcpy(p_buff, &eeprom.config_s.uniq_id, 4);
    //p_buff += 4;
    //*p_buff = ACK;

    app_can_send(CAN_TX_ID + (uint8_t)can_id, txbuffer, len);
}


static int32_t get_can_cmd(uint8_t* cmd)
{
    int32_t i;

    for(i = 0; i< CAN_CMD_MAX; i++)
    {
        if( memcmp(can_cmd[i].cmd , cmd, CAN_CTR_CMD_LEN) == 0 )
        {
            break;
        }
    }

    return i;
}

static void handle_can_cmd(can_cmd_e cmd)
{

	switch(cmd)
	{
		case CAN_CMD_RESET:
		break;

		case CAN_CMD_SENSOR_START:
			/* TODO*/
		break;


		case CAN_CMD_SENSOR_STOP:
			/* TODO*/
		break;

		case CAN_CMD_HI:
			sendAck(cmd);
		break;

		default:
		break;

	}
}

/*==================================================================================================
*                                      	GLOBAL FUNCTIONS
==================================================================================================*/
/**
  @fn void app_can_read()

  @brief reads out the received CAN data

  @param p_data : pointer to the buffer where CAN data to be stored
*/
void app_can_read(void * p_data)
{
#if (CAN_FD_SUPPORT)
    struct canfd_frame frame;
    int nbytes = read(can_sock, &frame, sizeof(frame));
    if (nbytes == sizeof(frame)) {
        memcpy(p_data, &frame, sizeof(frame));
    } else if (nbytes < 0) {
        perror("CAN FD Raw socket read");
    }
#else
	struct can_frame frame;
	int nbytes = read(can_sock, &frame, sizeof(frame));
	if (nbytes < 0) {
		perror("CAN FD Raw socket read");
		return;
	}
	if (nbytes < sizeof(frame)) {
		perror("read: Incomplete CAN FD frame");
		return;
	}
	memcpy(p_data, &frame, sizeof(frame));
#endif
}

/**
  @fn app_can_send(uint32_t id, char * p_data,  uint8_t len  )

  @brief reads out the received CAN data

  @param id : message id to be sent out

  @param p_data : pointer to the buffer containing byte type data

  @param len : length of the data packet

  @remark

*/

void app_can_send(uint32_t id, uint8_t * p_data, uint8_t len )
{
#if (CAN_FD_SUPPORT)
    struct canfd_frame frame = {0,};
    frame.can_id = id;
    frame.len = len;                    // canfd_frame은 .len 사용
    frame.flags = CANFD_BRS;            // ← 여기가 핵심! 2Mbps data phase 활성화
    memcpy(frame.data, p_data, len);

    int nbytes = write(can_sock, &frame, sizeof(struct canfd_frame));
#else
    struct can_frame frame = {0,};
    frame.can_id = id;
    frame.can_dlc = len;
    memcpy(frame.data, p_data, len);

    int nbytes = write(can_sock, &frame, sizeof(frame));
#endif

    if (nbytes < 0) {
        perror("CAN FD send");
        return;
    }
    if (nbytes < (CAN_FD_SUPPORT ? sizeof(struct canfd_frame) : sizeof(struct can_frame))) {
        perror("Incomplete CAN FD frame");
    }
}

/**
  @fn void app_can_link_up()

  @brief link up the CAN interface

*/
void app_can_link_up()
{
    char cmd[200] = {0,};

    snprintf(cmd, sizeof(cmd), "ip link set %s down", CAN_INTERFACE_NAME);
    system(cmd);

    snprintf(cmd, sizeof(cmd),
             "ip link set %s type can bitrate %d sample-point 0.8 "
             "dbitrate %d dsample-point 0.8 fd on restart-ms 100",
             CAN_INTERFACE_NAME, NOM_BIT_RATE, DATA_BIT_RATE);
    system(cmd);

    // CAN FD MTU
    snprintf(cmd, sizeof(cmd), "ip link set %s mtu 72", CAN_INTERFACE_NAME);
    system(cmd);

    snprintf(cmd, sizeof(cmd), "ip link set %s up", CAN_INTERFACE_NAME);
    system(cmd);
}
/**
  @fn app_can_init

  @brief initialize CAN socket

*/

void app_can_init()
{

	int8_t ret = 0;

	struct sockaddr_can addr;
	struct ifreq ifr;

	app_can_link_up();

	can_sock = socket(PF_CAN, SOCK_RAW, CAN_RAW);

#if	(CAN_FD_SUPPORT)
	int canfd_enabled = 1;
	ret = setsockopt(can_sock, SOL_CAN_RAW, CAN_RAW_FD_FRAMES, &canfd_enabled, sizeof(canfd_enabled));
	if(ret < 0){
		perror("setsockopt: CAN_RAW_FD_FRAMES ");
		return;
	}
#endif

	set_filter_id();

	strcpy(ifr.ifr_name, CAN_INTERFACE_NAME);

	ioctl(can_sock, SIOCGIFINDEX, &ifr);

	addr.can_family = AF_CAN;
	addr.can_ifindex = ifr.ifr_ifindex;

	ret = bind(can_sock, (struct sockaddr *)&addr, sizeof(addr));
	if(ret < 0){
		perror("bind:can");
		return;
	}
}

/**
  @fn CanThread

  @brief thread to read CAN message

  @remark CAN_EN can be 0 if CAN thread need to be disabled
*/

void * CanThread(void *vargp)
{

	struct canfd_frame frame;
	sendAck(CAN_CMD_HI);

	while (CAN_EN)
	{
		app_can_read(&frame);

		can_cmd_e cmd = get_can_cmd(frame.data);
		handle_can_cmd(cmd);

		//hexdump("Received CAN frame", frame.data, frame.len);
		// printf("CAN ID: 0x%03x\n", frame.can_id);
		// printf("data length: %d\n", frame.len);
		printf("Received frame data: %02X %02X %02X %02X\n", frame.data[0], frame.data[1], frame.data[2], frame.data[3]);

	}


	if (close(can_sock) < 0) {
		perror("Close CAN socket");
	} 

	pthread_exit((void *)0);
}



