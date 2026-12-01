#include "S32K144.h"
#include "clock_config.h"
#include "pin_mux.h"
#include "can_driver.h"
#include "obd.h"
#include "dtc.h"

CAN_Message_t tx = {0};
CAN_Message_t rx = {0};

/* Trang thai driver */
volatile CAN_Status_t init_status;
volatile CAN_Status_t tx_status;
volatile CAN_Status_t rx_status;

/* Bo dem debug */
volatile uint32_t rx_count = 0;
volatile uint32_t tx_count = 0;
volatile uint32_t tx_fail = 0;
volatile uint32_t obd_invalid = 0;

/* Thong tin loi CAN */
volatile uint32_t esr;
volatile uint8_t tec;
volatile uint8_t rec;

volatile uint8_t fault_temp_sensor = 0;
volatile uint8_t fault_misfire = 0;

volatile uint8_t current_dtc_count = 0;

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
    	if (fault_temp_sensor == 1u)
    	{
    	    DTC_Add(0x0115);
    	}

    	if (fault_misfire == 1u)
    	{
    	    DTC_Add(0x0300);
    	}


    	current_dtc_count = DTC_GetCount();


        rx_status = CAN_Receive(&rx);

        if (rx_status == CAN_OK)
        {
            rx_count++;

            /* Xu ly request OBD-II */
            if (OBD_ProcessRequest(&rx, &tx))
            {
                tx_status = CAN_Send(&tx);

                if (tx_status == CAN_OK)
                {
                    tx_count++;

                    PTD->PTOR = (1u << 15);
                }
                else
                {
                    tx_fail++;
                }
            }
            else
            {
                obd_invalid++;
            }
        }

        esr = CAN_GetErrorStatus();
        tec = CAN_GetTxErrorCount();
        rec = CAN_GetRxErrorCount();
    }
}
