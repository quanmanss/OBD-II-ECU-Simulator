#include "can_driver.h"
#include "S32K144.h"

#define TX_MB       0u
#define RX_MB       1u
#define MB_WORDS    4u
#define TIMEOUT     1000000u

#define CODE_RX_EMPTY   0x4u
#define CODE_TX_INACT   0x8u
#define CODE_TX_DATA    0xCu

#define MB_CS(mb)    CAN0->RAMn[(mb) * MB_WORDS + 0u]
#define MB_ID(mb)    CAN0->RAMn[(mb) * MB_WORDS + 1u]
#define MB_D0(mb)    CAN0->RAMn[(mb) * MB_WORDS + 2u]
#define MB_D1(mb)    CAN0->RAMn[(mb) * MB_WORDS + 3u]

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

    /* RX MB inactive trước khi cấu hình */
    MB_CS(RX_MB) = 0u;

    // RX Mailbox chỉ lọc theo đúng 11 bit ID 0x7DF của OBD-II request
    MB_ID(RX_MB) = (0x7DFu << 18);
    CAN0->RXIMR[RX_MB] = (0x7FFu << 18); // mask này bắt phải so khớp đúng 11 bit


    /* 10. RX MB sẵn sàng nhận */
    MB_CS(RX_MB) = (CODE_RX_EMPTY << 24);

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
    uint8_t i;

    if (msg == 0)
        return CAN_ERROR;

    if ((CAN0->IFLAG1 & (1UL << RX_MB)) == 0u)
        return CAN_NO_MESSAGE;

    cs = MB_CS(RX_MB);          /* đọc CS trước để khoá MB */
    id = MB_ID(RX_MB);
    d0 = MB_D0(RX_MB);
    d1 = MB_D1(RX_MB);
    (void)CAN0->TIMER;          /* đọc TIMER để mở khoá MB */

    CAN0->IFLAG1 = (1UL << RX_MB);
    MB_CS(RX_MB) = (CODE_RX_EMPTY << 24);   /* sẵn sàng nhận frame tiếp */

    msg->id  = (id >> 18) & 0x7FFu;
    msg->dlc = (uint8_t)((cs >> 16) & 0xFu);
    if (msg->dlc > 8u)
        msg->dlc = 8u;

    for (i = 0u; i < 4u; i++)
    {
        msg->data[i]      = (uint8_t)(d0 >> (24u - 8u * i));
        msg->data[i + 4u] = (uint8_t)(d1 >> (24u - 8u * i));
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
