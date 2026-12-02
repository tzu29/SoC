
#include "xparameters.h"
#include "xgpio.h"
#include "xscugic.h"
#include "xil_exception.h"
#include "xil_printf.h"
#include "xil_types.h"
#include "xstatus.h"
#include "xuartps.h"
#include "xtime_l.h"
#include "sleep.h"

/* ===== Device IDs ===== */
#define LED_DEVICE_ID     XPAR_AXI_GPIO_1_DEVICE_ID
#define BTN_DEVICE_ID     XPAR_AXI_GPIO_0_DEVICE_ID
#define GIC_DEVICE_ID     XPAR_SCUGIC_0_DEVICE_ID
#define UART_DEVICE_ID    XPAR_XUARTPS_0_DEVICE_ID

#define BTN_INTERRUPT_ID \
    XPAR_FABRIC_AXI_GPIO_0_IP2INTC_IRPT_INTR

/* ===== GPIO ===== */
#define GPIO_CHANNEL      1U
#define BTN_MASK          0x01U
#define LED_COUNT         8U

/* ===== Timing ===== */
#define STEP_TICKS \
    ((XTime)(COUNTS_PER_SECOND / 5U))

#define DEBOUNCE_TICKS \
    ((XTime)(COUNTS_PER_SECOND / 20U))

/* ===== Instances ===== */
static XGpio LedGpio;
static XGpio BtnGpio;
static XScuGic Gic;
static XUartPs Uart;

/* ===== Shared variables ===== */
static volatile u32 RestartRequest = 0U;
static volatile u32 InterruptCount = 0U;
static volatile u32 PressCount = 0U;

static u32 LedIndex = 0U;

/* ===== UART TX ===== */
static void UART_Send(const char *Text)
{
    while (*Text != '\0') {
        XUartPs_SendByte(
            XPAR_XUARTPS_0_BASEADDR,
            (u8)*Text
        );
        Text++;
    }
}

/* ===== UART RX (non-blocking) ===== */
static void UART_Receive(void)
{
    u8 Data;

    if (XUartPs_IsReceiveData(
            XPAR_XUARTPS_0_BASEADDR)) {

        Data = XUartPs_RecvByte(
            XPAR_XUARTPS_0_BASEADDR);

        if (Data == 'r' || Data == 'R') {
            RestartRequest = 1U;
            UART_Send("\r\n[RX] Restart requested\r\n");
        }
        else if (Data == 's' || Data == 'S') {
            xil_printf(
                "\r\n[STATUS] LED=%d IRQ=%d Press=%d\r\n",
                (int)LedIndex,
                (int)InterruptCount,
                (int)PressCount
            );
        }
    }
}

/* ===== Button ISR ===== */
static void ButtonHandler(void *CallbackRef)
{
    XGpio *Gpio = (XGpio *)CallbackRef;
    u32 Pending;
    u32 Buttons;
    XTime Now;

    static XTime LastPress = 0;
    static u32 HaveLastPress = 0U;

    /*
     * 1. ISR entry: Disable interrupt
     */
    XGpio_InterruptDisable(
        Gpio, XGPIO_IR_CH1_MASK);

    /*
     * 2. Read Pending register
     */
    Pending = XGpio_InterruptGetStatus(Gpio);

    /*
     * 3. Check interrupt source
     */
    if ((Pending & XGPIO_IR_CH1_MASK) != 0U) {

        InterruptCount++;

        Buttons = XGpio_DiscreteRead(
            Gpio, GPIO_CHANNEL);

        /*
         * 4. Clear Pending register
         */
        XGpio_InterruptClear(
            Gpio, XGPIO_IR_CH1_MASK);

        /*
         * 5. Button debounce
         */
        if ((Buttons & BTN_MASK) != 0U) {

            XTime_GetTime(&Now);

            if ((HaveLastPress == 0U) ||
                ((Now - LastPress) >= DEBOUNCE_TICKS)) {

                LastPress = Now;
                HaveLastPress = 1U;

                PressCount++;
                RestartRequest = 1U;
            }
        }
    }

    /*
     * 6. ISR exit: Enable interrupt
     */
    XGpio_InterruptEnable(
        Gpio, XGPIO_IR_CH1_MASK);
    xil_printf("[BUTTON/RX] Restart at LED0\r\n");
}

/* ===== Initialize GPIO ===== */
static int InitGPIO(void)
{
    int Status;

    Status = XGpio_Initialize(
        &LedGpio, LED_DEVICE_ID);

    if (Status != XST_SUCCESS)
        return XST_FAILURE;

    Status = XGpio_Initialize(
        &BtnGpio, BTN_DEVICE_ID);

    if (Status != XST_SUCCESS)
        return XST_FAILURE;

    /* LED output */
    XGpio_SetDataDirection(
        &LedGpio, GPIO_CHANNEL, 0x00U);

    /* Button input */
    XGpio_SetDataDirection(
        &BtnGpio, GPIO_CHANNEL, 0xFFFFFFFFU);

    XGpio_DiscreteWrite(
        &LedGpio, GPIO_CHANNEL, 0x01U);

    return XST_SUCCESS;
}

/* ===== Initialize UART ===== */
static int InitUART(void)
{
    XUartPs_Config *Config;
    int Status;

    Config = XUartPs_LookupConfig(
        UART_DEVICE_ID);

    if (Config == NULL)
        return XST_FAILURE;

    Status = XUartPs_CfgInitialize(
        &Uart, Config, Config->BaseAddress);

    if (Status != XST_SUCCESS)
        return Status;

    XUartPs_SetBaudRate(&Uart, 115200);

    return XST_SUCCESS;
}

/* ===== Install ISR ===== */
static int SetupInterrupts(void)
{
    XScuGic_Config *Config;
    int Status;

    Config = XScuGic_LookupConfig(
        GIC_DEVICE_ID);

    if (Config == NULL)
        return XST_FAILURE;

    Status = XScuGic_CfgInitialize(
        &Gic, Config, Config->CpuBaseAddress);

    if (Status != XST_SUCCESS)
        return Status;

    Xil_ExceptionInit();

    Xil_ExceptionRegisterHandler(
        XIL_EXCEPTION_ID_INT,
        (Xil_ExceptionHandler)
            XScuGic_InterruptHandler,
        &Gic
    );

    /*
     * AXI GPIO interrupt:
     * Active-high, level-sensitive
     */
    XScuGic_SetPriorityTriggerType(
        &Gic,
        BTN_INTERRUPT_ID,
        0xA0,
        0x1
    );

    /* Install ISR */
    Status = XScuGic_Connect(
        &Gic,
        BTN_INTERRUPT_ID,
        (Xil_InterruptHandler)ButtonHandler,
        &BtnGpio
    );

    if (Status != XST_SUCCESS)
        return Status;

    /* Disable before configuration */
    XGpio_InterruptGlobalDisable(&BtnGpio);

    XGpio_InterruptDisable(
        &BtnGpio, XGPIO_IR_CH1_MASK);

    /* Clear old Pending */
    XGpio_InterruptClear(
        &BtnGpio, XGPIO_IR_CH1_MASK);

    XScuGic_Enable(
        &Gic, BTN_INTERRUPT_ID);

    XGpio_InterruptEnable(
        &BtnGpio, XGPIO_IR_CH1_MASK);

    XGpio_InterruptGlobalEnable(&BtnGpio);

    Xil_ExceptionEnable();

    return XST_SUCCESS;
}

/* ===== Main ===== */
int main(void)
{
    int Status;
    XTime Now;
    XTime LastStep;
    u32 Restarted;
    u32 LedChanged;
    Status = InitUART();
    xil_printf("\r\n========================\r\n");
    xil_printf("Zynq Interrupt LED Test\r\n");
    xil_printf("========================\r\n");

    /* 1. Init GPIO */
    Status = InitGPIO();

    if (Status != XST_SUCCESS) {
        xil_printf("[ERROR] GPIO Init failed\r\n");
        return XST_FAILURE;
    }

    xil_printf("[OK] GPIO Init\r\n");

    /* 2. Init UART */
    //Status = InitUART();

    if (Status != XST_SUCCESS) {
        xil_printf("[ERROR] UART Init failed\r\n");
        return XST_FAILURE;
    }

    UART_Send("[OK] UART Tx/Rx Init\r\n");

    /* 3. Install ISR */
    Status = SetupInterrupts();

    if (Status != XST_SUCCESS) {
        xil_printf("[ERROR] ISR setup failed\r\n");
        return XST_FAILURE;
    }

    xil_printf("[OK] ISR installed\r\n");
    xil_printf("[RUN] LED0 -> LED7\r\n");
    xil_printf("[RUN] Press S6 to restart\r\n");
    xil_printf("[UART] r=restart, s=status\r\n");

    XTime_GetTime(&LastStep);

    while (1) {

        Restarted = 0U;
        LedChanged = 0U;

        /* UART Rx */
        UART_Receive();

        Xil_ExceptionDisable();

        XTime_GetTime(&Now);

        /* Button interrupt or UART restart */
        if (RestartRequest != 0U) {

            RestartRequest = 0U;
            LedIndex = 0U;
            LastStep = Now;

            XGpio_DiscreteWrite(
                &LedGpio,
                GPIO_CHANNEL,
                1U << LedIndex
            );

            Restarted = 1U;
            LedChanged = 1U;
        }

        /* Normal LED running */
        else if ((Now - LastStep) >= STEP_TICKS) {

            LedIndex =
                (LedIndex + 1U) % LED_COUNT;

            LastStep = Now;

            XGpio_DiscreteWrite(
                &LedGpio,
                GPIO_CHANNEL,
                1U << LedIndex
            );

            LedChanged = 1U;
        }

        Xil_ExceptionEnable();

        /*if (Restarted != 0U) {
            xil_printf(
                "[BUTTON/RX] Restart at LED0\r\n");
        }*/

        if (LedChanged != 0U) {
            xil_printf(
                "[LED] LED%d Output=0x%02x\r\n",
                (int)LedIndex,
                (unsigned int)(1U << LedIndex)
            );
        }

        usleep(1000);
    }
}
