#include "S32K144.h"
#include "clock_config.h"
#include "pin_mux.h"
#include "can_driver.h"
#include "obd.h"

CAN_Message_t tx = {0};
CAN_Message_t rx = {0};

volatile CAN_Status_t init_status;
volatile CAN_Status_t tx_status;
volatile CAN_Status_t rx_status;

volatile uint32_t tx_count = 0;
volatile uint32_t rx_count = 0;
volatile uint32_t tx_fail = 0;
volatile uint32_t obd_invalid = 0;

volatile uint32_t esr;
volatile uint8_t tec;
volatile uint8_t rec;

/* Bien debug de gui truy van */
volatile uint8_t request = 0;



CAN_ErrorInfo_t can_error;

int main(void)
{
    CLOCK_DRV_Init(&clockMan1_InitConfig0);

    PINS_DRV_Init(NUM_OF_CONFIGURED_PINS0,
                  g_pin_mux_InitConfigArr0);

    init_status = CAN_Init(CAN_MODE_NORMAL);

    if (init_status != CAN_OK)
    {
        while (1) {}
    }



    while (1)
    {
    	if (request != 0u)
    	{
    	    uint8_t valid = 1u;

    	    switch (request)
    	    {
    	        case 1:
    	            OBD_CreateRequest(&tx,
    	                ID_OBD_REQ_ENGINE, 0x01, 0x0C);
    	            break;

    	        case 2:
    	            OBD_CreateRequest(&tx,
    	                ID_OBD_REQ_TEMP, 0x01, 0x05);
    	            break;

    	        case 3:
    	            OBD_CreateRequest(&tx,
    	                ID_OBD_REQ_ENGINE, 0x03, 0);
    	            break;

    	        case 4:
    	            OBD_CreateRequest(&tx,
    	                ID_OBD_REQ_TEMP, 0x03, 0);
    	            break;

    	        case 5:
    	            OBD_CreateRequest(&tx,
    	                ID_OBD_REQ_ENGINE, 0x04, 0);
    	            break;

    	        case 6:
    	            OBD_CreateRequest(&tx,
    	                ID_OBD_REQ_TEMP, 0x04, 0);
    	            break;

    	        default:
    	            valid = 0u;
    	            break;
    	    }

    	    if (valid)
    	    {
    	        tx_status = CAN_Send(&tx);

    	        if (tx_status == CAN_OK)
    	            tx_count++;
    	        else
    	            tx_fail++;
    	    }

    	    request = 0;
    	}

        /* Nhan response */
        rx_status = CAN_Receive(&rx);

        if (rx_status == CAN_OK)
        {
            rx_count++;

            if (rx.id == ID_OBD_RES_ENGINE ||
                rx.id == ID_OBD_RES_TEMP)
            {
                if (OBD_ProcessResponse(&rx))
                    PTD->PTOR = (1u << 15);
                else
                    obd_invalid++;
            }
        }

        /* Giam sat loi CAN */
        CAN_GetErrorInfo(&can_error);
        esr = CAN_GetErrorStatus();
        tec = CAN_GetTxErrorCount();
        rec = CAN_GetRxErrorCount();
    }
}
