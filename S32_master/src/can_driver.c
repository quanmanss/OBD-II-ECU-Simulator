#include "can_driver.h"
#include "S32K144.h"
#include "can_matrix.h"


#define TX_MB       0u
#define RX_MB_FIRST    1u
#define RX_MB_LAST     4u
#define MB_WORDS    4u
#define TIMEOUT     1000000u

#define CODE_RX_EMPTY   0x4u
#define CODE_TX_INACT   0x8u
#define CODE_TX_DATA    0xCu

#define MB_CS(mb)    CAN0->RAMn[(mb) * MB_WORDS + 0u]
#define MB_ID(mb)    CAN0->RAMn[(mb) * MB_WORDS + 1u]
#define MB_D0(mb)    CAN0->RAMn[(mb) * MB_WORDS + 2u]
#define MB_D1(mb)    CAN0->RAMn[(mb) * MB_WORDS + 3u]

static const uint32_t rx_ids[] =
{
		ID_OBD_RES_ENGINE,  // MB1 - 0x7E8
		ID_OBD_RES_TEMP,    // MB2 - 0x7E9
		ID_ENGINE_ERROR,   // MB3 - 0x081
		ID_TEMP_ERROR      // MB4 - 0x082
};
/* Chờ bit trong MCR đạt trạng thái mong muốn */
static int WaitMCR(uint32_t mask, int set)
{
    uint32_t t = TIMEOUT;
    while (t--)
    {
        if (((CAN0->MCR & mask) != 0u) == (set != 0))
            return 1;
    }
    return 0;
}

CAN_Status_t CAN_Init(CAN_Mode_t mode)
{
    uint32_t i;

    /* 1. Clock nguồn: bật SOSCDIV2 = chia 1 (SOSC 8 MHz) */
    SCG->SOSCDIV = (SCG->SOSCDIV & ~SCG_SOSCDIV_SOSCDIV2_MASK)
                 | SCG_SOSCDIV_SOSCDIV2(1);

    /* 2. Clock cho FlexCAN0 */
    PCC->PCCn[PCC_FlexCAN0_INDEX] |= PCC_PCCn_CGC_MASK;

    /* 3. Chân CAN (chỉ cần cho normal mode): PTE4 = RX, PTE5 = TX */
    PCC->PCCn[PCC_PORTE_INDEX] |= PCC_PCCn_CGC_MASK;
    PORTE->PCR[4] = PORT_PCR_MUX(5);
    PORTE->PCR[5] = PORT_PCR_MUX(5);

    /* 4. Chọn clock source rồi bật module */
    CAN0->MCR |= CAN_MCR_MDIS_MASK;  // disable ngoại vi
    CAN0->CTRL1 &= ~CAN_CTRL1_CLKSRC_MASK;      /* chọn nguồn clock, 0 = SOSCDIV2 */
    CAN0->MCR &= ~CAN_MCR_MDIS_MASK; // enable ngoại vi
    // Vì FlexCAN yêu cầu chọn nguồn clock
    // khi module đang ở trạng thái Disable

    if (!WaitMCR(CAN_MCR_FRZACK_MASK, 1))
        return CAN_TIMEOUT;

    /* 5. Soft reset */
    CAN0->MCR |= CAN_MCR_SOFTRST_MASK;
    if (!WaitMCR(CAN_MCR_SOFTRST_MASK, 0))
        return CAN_TIMEOUT;

    /* 6. Bit timing: 8 MHz, 16 tq, 500 kbps, sample point 75% */
    CAN0->CTRL1 = CAN_CTRL1_PRESDIV(0)
                | CAN_CTRL1_PROPSEG(6)
                | CAN_CTRL1_PSEG1(3)
                | CAN_CTRL1_PSEG2(3)
                | CAN_CTRL1_RJW(3);

    if (mode == CAN_MODE_LOOPBACK)
        CAN0->CTRL1 |= CAN_CTRL1_LPB_MASK;
    else
        CAN0->CTRL1 &= ~CAN_CTRL1_LPB_MASK;

    CAN0->CTRL1 &= ~CAN_CTRL1_LOM_MASK;

    /* 7. Khởi tạo MB MCR: 32 MB, không FIFO */
    CAN0->MCR = (CAN0->MCR & ~(CAN_MCR_MAXMB_MASK |
                              CAN_MCR_RFEN_MASK |
                              CAN_MCR_SRXDIS_MASK |
                              CAN_MCR_IRMQ_MASK))
              | CAN_MCR_MAXMB(31);

    if (mode == CAN_MODE_NORMAL)
        CAN0->MCR |= CAN_MCR_SRXDIS_MASK;

    /* 8. Xoá RAM mailbox */
    for (i = 0u; i < 128u; i++)
        CAN0->RAMn[i] = 0u;

    /* 9. Enable Individual Acceptance Mask */
    CAN0->MCR |= CAN_MCR_IRMQ_MASK;

    /* TX MB inactive */
    MB_CS(TX_MB) = (CODE_TX_INACT << 24);

    /* 10. Configure RX Mailboxes */
    for (i = RX_MB_FIRST; i <= RX_MB_LAST; i++)
    {
        MB_CS(i) = 0u;

        MB_ID(i) = rx_ids[i - RX_MB_FIRST] << 18;

        CAN0->RXIMR[i] = (0x7FFu << 18);

        MB_CS(i) = (CODE_RX_EMPTY << 24);
    }

    /* Clear interrupt flags */
    CAN0->IFLAG1 = 0xFFFFFFFFu;

    /* 11. Thoát freeze */
    CAN0->MCR &= ~CAN_MCR_HALT_MASK;
    if (!WaitMCR(CAN_MCR_FRZACK_MASK, 0))
        return CAN_TIMEOUT;
    if (!WaitMCR(CAN_MCR_NOTRDY_MASK, 0))
        return CAN_TIMEOUT;

    return CAN_OK;
}

CAN_Status_t CAN_Send(const CAN_Message_t *msg)
{
    uint32_t d0 = 0u, d1 = 0u, t;
    uint8_t i;

    if (msg == 0 || msg->dlc > 8u || msg->id > 0x7FFu)
        return CAN_ERROR; // dlc quá 8byte hoặc id dài quá 11 bit

    for (i = 0u; i < msg->dlc; i++)
    {
        if (i < 4u) d0 |= (uint32_t)msg->data[i] << (24u - 8u * i);
        else        d1 |= (uint32_t)msg->data[i] << (24u - 8u * (i - 4u));
    }  // chuyển từ 8byte sang 2 biến 32 bit ghi vào MB

    /* Đảm bảo MB inactive, xoá cờ cũ */
    MB_CS(TX_MB) = (CODE_TX_INACT << 24);
    CAN0->IFLAG1 = (1UL << TX_MB);

    MB_D0(TX_MB) = d0;
    MB_D1(TX_MB) = d1;
    MB_ID(TX_MB) = (msg->id << 18);

    /* Ghi CS cuối cùng để bắt đầu gửi */
    MB_CS(TX_MB) = (CODE_TX_DATA << 24) | ((uint32_t)msg->dlc << 16);

    t = TIMEOUT;
    while ((CAN0->IFLAG1 & (1UL << TX_MB)) == 0u)
    {
        if (t-- == 0u)
        {
            MB_CS(TX_MB) = (CODE_TX_INACT << 24);   /* huỷ, tránh kẹt MB */
            CAN0->IFLAG1 = (1UL << TX_MB);
            return CAN_TIMEOUT;
        }
    }

    CAN0->IFLAG1 = (1UL << TX_MB);
    return CAN_OK;
}

CAN_Status_t CAN_Receive(CAN_Message_t *msg)
{
    uint32_t cs, id, d0, d1;
    uint32_t mb;
    uint8_t i;

    if (msg == 0)
        return CAN_ERROR;

    /* Tim RX Mailbox co ban tin */
    for (mb = RX_MB_FIRST; mb <= RX_MB_LAST; mb++)
    {
        if (CAN0->IFLAG1 & (1UL << mb))
            break;
    }

    if (mb > RX_MB_LAST)
        return CAN_NO_MESSAGE;

    /* Doc Mailbox */
    cs = MB_CS(mb);
    id = MB_ID(mb);
    d0 = MB_D0(mb);
    d1 = MB_D1(mb);

    /* Clear flag va unlock */
    CAN0->IFLAG1 = (1UL << mb);
    (void)CAN0->TIMER;

    /* Giai ma ban tin */
    msg->id = (id >> 18) & 0x7FFu;
    msg->dlc = (uint8_t)((cs >> 16) & 0xFu);

    if (msg->dlc > 8u)
        msg->dlc = 8u;

    for (i = 0u; i < 4u; i++)
    {
        msg->data[i] =
            (uint8_t)(d0 >> (24u - 8u * i));

        msg->data[i + 4u] =
            (uint8_t)(d1 >> (24u - 8u * i));
    }

    return CAN_OK;
}
uint32_t CAN_GetErrorStatus(void)
{
    return CAN0->ESR1;
}

uint8_t CAN_GetTxErrorCount(void)
{
    return (uint8_t)(CAN0->ECR & 0xFFu);
}

uint8_t CAN_GetRxErrorCount(void)
{
    return (uint8_t)((CAN0->ECR >> 8) & 0xFFu);
}

void CAN_GetErrorInfo(CAN_ErrorInfo_t *error)
{
    uint32_t ecr = CAN0->ECR;
    uint32_t esr = CAN0->ESR1;

    error->tec = ecr & 0xFFu;
    error->rec = (ecr >> 8) & 0xFFu;

    error->bus_state = (esr >> 4) & 0x03u;

    error->ack_error =
        (esr & CAN_ESR1_ACKERR_MASK) != 0u;

    error->bit_error =
        (esr & (CAN_ESR1_BIT0ERR_MASK |
                CAN_ESR1_BIT1ERR_MASK)) != 0u;

    error->crc_error =
        (esr & CAN_ESR1_CRCERR_MASK) != 0u;

    error->form_error =
        (esr & CAN_ESR1_FRMERR_MASK) != 0u;

    error->stuff_error =
        (esr & CAN_ESR1_STFERR_MASK) != 0u;
}
