#include "xparameters.h"
#include "xscugic.h"
#include "xil_exception.h"
#include "xil_io.h"
#include "xil_printf.h"
#include "xil_types.h"
#include "xstatus.h"
#include "xtime_l.h"
#include "xuartps.h"
#include "sleep.h"

#define IP_BASEADDR       XPAR_GPIO_DEBOUNCE_0_BASEADDR
#define BTN_INTERRUPT_ID  XPAR_FABRIC_GPIO_DEBOUNCE_0_IP2INTC_IRPT_INTR
#define UART_DEVICE_ID    XPAR_XUARTPS_0_DEVICE_ID
#define UART_BASEADDR     XPAR_XUARTPS_0_BASEADDR

#define GIC_DEVICE_ID XPAR_SCUGIC_0_DEVICE_ID

/* Register map implemented by axi_gpio_debounce.v */
#define IP_LED_OFFSET       0x00U /* RW: LED outputs */
#define IP_BUTTON_OFFSET    0x04U /* RO: debounced button state */
#define IP_IRQ_EN_OFFSET    0x08U /* RW: interrupt enable mask */
#define IP_IRQ_PEND_OFFSET  0x0CU /* R/W1C: interrupt pending */
#define BUTTON_MASK        0x01U
#define LED_COUNT          8U
#define STEP_TICKS ((XTime)(COUNTS_PER_SECOND / 5U)) /* 200 ms */

static XScuGic Gic;
static XUartPs Uart;
static volatile u32 RestartRequest = 0U;
static volatile u32 InterruptCount = 0U;
static volatile u32 PressCount = 0U;
static u32 LedIndex = 0U;

static void LED_Show(u32 index)
{
    Xil_Out32(IP_BASEADDR + IP_LED_OFFSET, 1U << index);
}

static int InitUART(void)
{
    XUartPs_Config *cfg = XUartPs_LookupConfig(UART_DEVICE_ID);
    int status;
    if (cfg == NULL) return XST_FAILURE;
    status = XUartPs_CfgInitialize(&Uart, cfg, cfg->BaseAddress);
    if (status != XST_SUCCESS) return status;
    return XUartPs_SetBaudRate(&Uart, 115200U);
}

static void PollUART(void)
{
    u8 ch;
    if (!XUartPs_IsReceiveData(UART_BASEADDR)) return;
    ch = XUartPs_RecvByte(UART_BASEADDR);
    if ((ch == 'r') || (ch == 'R')) {
        RestartRequest = 1U;
        xil_printf("\r\n[RX] Restart requested\r\n");
    } else if ((ch == 's') || (ch == 'S')) {
        xil_printf("\r\n[STATUS] LED=%d IRQ=%d Press=%d Btn=%d\r\n",
                   (int)LedIndex, (int)InterruptCount, (int)PressCount,
                   (int)(Xil_In32(IP_BASEADDR + IP_BUTTON_OFFSET) & BUTTON_MASK));
    }
}

/* Hardware debounce already provides one rising event per press.
 * The ISR acknowledges IP_IRQ_PEND_OFFSET (write-1-to-clear), not XGpio.
 */
static void ButtonHandler(void *CallbackRef)
{
    u32 pending;
    (void)CallbackRef;
    pending = Xil_In32(IP_BASEADDR + IP_IRQ_PEND_OFFSET);
    if ((pending & BUTTON_MASK) != 0U) {
        Xil_Out32(IP_BASEADDR + IP_IRQ_PEND_OFFSET, BUTTON_MASK);
        InterruptCount++;
        PressCount++;
        RestartRequest = 1U;
    }
    xil_printf("[BUTTON/RX] Restart at LED0\r\n");
}

static int SetupInterrupts(void)
{
    int status;
    XScuGic_Config *cfg = XScuGic_LookupConfig(GIC_DEVICE_ID);
    if (cfg == NULL) return XST_FAILURE;
    status = XScuGic_CfgInitialize(&Gic, cfg, cfg->CpuBaseAddress);
    if (status != XST_SUCCESS) return status;

    Xil_ExceptionInit();
    Xil_ExceptionRegisterHandler(XIL_EXCEPTION_ID_INT,
                (Xil_ExceptionHandler)XScuGic_InterruptHandler, &Gic);

    /* The Verilog ip2intc_irpt output is active-HIGH level sensitive. */
    XScuGic_SetPriorityTriggerType(&Gic, BTN_INTERRUPT_ID, 0xA0U, 0x01U);
    status = XScuGic_Connect(&Gic, BTN_INTERRUPT_ID,
                             (Xil_ExceptionHandler)ButtonHandler, NULL);
    if (status != XST_SUCCESS) return status;

    /* Clear any stale pending event, then enable the custom IP IRQ. */
    Xil_Out32(IP_BASEADDR + IP_IRQ_EN_OFFSET, 0U);
    Xil_Out32(IP_BASEADDR + IP_IRQ_PEND_OFFSET, BUTTON_MASK);
    XScuGic_Enable(&Gic, BTN_INTERRUPT_ID);
    Xil_Out32(IP_BASEADDR + IP_IRQ_EN_OFFSET, BUTTON_MASK);
    Xil_ExceptionEnable();
    return XST_SUCCESS;
}

int main(void)
{
    int status;
    XTime now, lastStep;
    u32 ledChanged, restarted;

    status = InitUART();
    if (status != XST_SUCCESS) {
        /* stdout also uses PS7 UART1 in the supplied BSP, so this may print. */
        xil_printf("[ERROR] UART initialization failed\r\n");
        return XST_FAILURE;
    }

    xil_printf("\r\n=== Zynq Custom AXI GPIO Debounce ===\r\n");
    LED_Show(0U);

    status = SetupInterrupts();
    if (status != XST_SUCCESS) {
        xil_printf("[ERROR] GIC / custom IP IRQ setup failed\r\n");
        return XST_FAILURE;
    }

    xil_printf("[OK] Custom IP ready; LED0 -> LED7\r\n");
    xil_printf("[RUN] S6 or UART r: restart LED0; UART s: status\r\n");
    XTime_GetTime(&lastStep);

    while (1) {
        ledChanged = 0U;
        PollUART();

        Xil_ExceptionDisable();
        XTime_GetTime(&now);
        if (RestartRequest != 0U) {
            RestartRequest = 0U;
            LedIndex = 0U;
            LED_Show(LedIndex);
            lastStep = now;
            ledChanged = 1U;
            restarted = 1U;
        } else if ((now - lastStep) >= STEP_TICKS) {
            LedIndex = (LedIndex + 1U) % LED_COUNT;
            LED_Show(LedIndex);
            lastStep = now;
            ledChanged = 1U;
        }
        Xil_ExceptionEnable();

        if (ledChanged != 0U)
            xil_printf("[LED] LED%d Output=0x%02x\r\n",
                       (int)LedIndex, (unsigned int)(1U << LedIndex));
        usleep(1000U);
    }
}
