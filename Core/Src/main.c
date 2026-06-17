/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include <stdbool.h>
#include <string.h>

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "vesc/vescuart.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
UART_HandleTypeDef huart1;
UART_HandleTypeDef huart2;

/* USER CODE BEGIN PV */
VescUart_t vesc;   // VESC通讯实例，挂在huart1上

// 正转 -> 刹车缓冲 -> 反转 -> 刹车缓冲 -> 重复
typedef enum {
    PHASE_FORWARD,
    PHASE_BRAKE_TO_REVERSE,   // 正转切反转之间的刹车缓冲
    PHASE_REVERSE,
    PHASE_BRAKE_TO_FORWARD    // 反转切正转之间的刹车缓冲
} DrivePhase;

static DrivePhase phase = PHASE_FORWARD;
static uint32_t phaseStartTick = 0;

#define FORWARD_DURATION_MS  2000   // 正转多久(ms)
#define REVERSE_DURATION_MS  2000   // 反转多久(ms)
#define BRAKE_DURATION_MS     300   // 掉头前刹车缓冲多久(ms)
#define FORWARD_DUTY         0.7   // 正转占空比
#define REVERSE_DUTY        -0.7f   // 反转占空比(负数)
#define BRAKE_CURRENT        1.0f   // 刹车缓冲用的电流(A)

// ---- 故障检测与恢复 ----
static bool inFaultRecovery = false;
static uint32_t faultRecoveryStartTick = 0;
#define FAULT_RECOVERY_MS    500    // 故障后冷却多久(ms)再恢复正常控制

static uint32_t lastFaultCheckTick = 0;
#define FAULT_CHECK_INTERVAL_MS 200 // 多久查一次故障状态
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_USART1_UART_Init(void);
static void MX_USART2_UART_Init(void);
/* USER CODE BEGIN PFP */
// 函数前置声明
const char* VescUart_FaultCodeName(mc_fault_code fault_code);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
static uint32_t lastHeartbeatTick = 0;
/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{
  /* MCU Configuration--------------------------------------------------------*/
  HAL_Init();

  /* Configure the system clock */
  SystemClock_Config();

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_USART1_UART_Init();
  MX_USART2_UART_Init();

  /* USER CODE BEGIN 2 */
  VescUart_Init(&vesc, &huart1, 100);   // 跟VESC通讯，挂在 huart1 上

  phaseStartTick = HAL_GetTick();
  lastFaultCheckTick = HAL_GetTick();
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    uint32_t now = HAL_GetTick();
    uint32_t elapsed = now - phaseStartTick;

    /* =====================================================================
     * 1) 定期查一下VESC有没有报故障，并通过全新的 huart2 发送给电脑
     * ===================================================================== */
    if (now - lastFaultCheckTick >= FAULT_CHECK_INTERVAL_MS) {
        lastFaultCheckTick = now;

        if (now - lastHeartbeatTick >= 2000) {
        	lastHeartbeatTick = now;
                    const char *hb = "STM32 Normal Running...\r\n";
                    HAL_UART_Transmit(&huart2, (uint8_t*)hb, strlen(hb), 50);
                }
        if (VescUart_GetVescValues(&vesc) && vesc.data.error != FAULT_CODE_NONE) {
            if (!inFaultRecovery) {
                inFaultRecovery = true;
                faultRecoveryStartTick = now;

                // 【已修改】全部改为通过 huart2 发送，对电脑输出清爽、无乱码的日志
                const char *prefix = "\r\n>>>>> VESC FAULT DETECTED: ";
                HAL_UART_Transmit(&huart2, (uint8_t*)prefix, strlen(prefix), 50);

                const char *fault_name = VescUart_FaultCodeName(vesc.data.error);
                HAL_UART_Transmit(&huart2, (uint8_t*)fault_name, strlen(fault_name), 50);

                const char *suffix = " <<<<<\r\n";
                HAL_UART_Transmit(&huart2, (uint8_t*)suffix, strlen(suffix), 50);
            }
        }
    }

    /* =====================================================================
     * 2) 如果在故障冷却期，发安全指令(松开)
     * ===================================================================== */
    if (inFaultRecovery) {
        VescUart_SetDuty(&vesc, 0.0f);

        if (now - faultRecoveryStartTick >= FAULT_RECOVERY_MS) {
            inFaultRecovery = false;
            phase = PHASE_FORWARD;
            phaseStartTick = now;
        }
    }
    /* =====================================================================
     * 3) 正常情况: 正转 -> 刹车缓冲 -> 反转 -> 刹车缓冲 -> 重复
     * ===================================================================== */
    else {
        switch (phase) {
            case PHASE_FORWARD:
                VescUart_SetDuty(&vesc, FORWARD_DUTY);
                if (elapsed >= FORWARD_DURATION_MS) {
                    phase = PHASE_BRAKE_TO_REVERSE;
                    phaseStartTick = now;
                }
                break;

            case PHASE_BRAKE_TO_REVERSE:
                VescUart_SetBrakeCurrent(&vesc, BRAKE_CURRENT);
                if (elapsed >= BRAKE_DURATION_MS) {
                    phase = PHASE_REVERSE;
                    phaseStartTick = now;
                }
                break;

            case PHASE_REVERSE:
                VescUart_SetDuty(&vesc, REVERSE_DUTY);
                if (elapsed >= REVERSE_DURATION_MS) {
                    phase = PHASE_BRAKE_TO_FORWARD;
                    phaseStartTick = now;
                }
                break;

            case PHASE_BRAKE_TO_FORWARD:
                VescUart_SetBrakeCurrent(&vesc, BRAKE_CURRENT);
                if (elapsed >= BRAKE_DURATION_MS) {
                    phase = PHASE_FORWARD;
                    phaseStartTick = now;
                }
                break;
        }
    }


    HAL_Delay(20);   // 循环节奏
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE2);

  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_NONE;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_HSI;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_0) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief USART1 Initialization Function
  */
static void MX_USART1_UART_Init(void)
{
  huart1.Instance = USART1;
  huart1.Init.BaudRate = 115200;
  huart1.Init.WordLength = UART_WORDLENGTH_8B;
  huart1.Init.StopBits = UART_STOPBITS_1;
  huart1.Init.Parity = UART_PARITY_NONE;
  huart1.Init.Mode = UART_MODE_TX_RX;
  huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart1.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart1) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief USART2 Initialization Function
  */
static void MX_USART2_UART_Init(void)
{
  huart2.Instance = USART2;
  huart2.Init.BaudRate = 115200;
  huart2.Init.WordLength = UART_WORDLENGTH_8B;
  huart2.Init.StopBits = UART_STOPBITS_1;
  huart2.Init.Parity = UART_PARITY_NONE;
  huart2.Init.Mode = UART_MODE_TX_RX;
  huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart2.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart2) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief GPIO Initialization Function
  */
static void MX_GPIO_Init(void)
{
  __HAL_RCC_GPIOA_CLK_ENABLE();
}

/* USER CODE BEGIN 4 */
// ==========================================
// 【核心修复】将函数的肉体实体写在代码底部，供链接器寻找
// ==========================================
/**
  * @brief 将底层传出的 mc_fault_code 转换成直观的文本
  */
const char* VescUart_FaultCodeName(mc_fault_code fault_code) {
    switch (fault_code) {
        case FAULT_CODE_NONE:                            return "NONE (正常)";
        case FAULT_CODE_OVER_VOLTAGE:                    return "OVER_VOLTAGE (总电压过高)";
        case FAULT_CODE_UNDER_VOLTAGE:                   return "UNDER_VOLTAGE (输入欠压)";
        case FAULT_CODE_DRV:                             return "DRV (驱动芯片级故障)";
        case FAULT_CODE_ABS_OVER_CURRENT:               return "ABS_OVER_CURRENT (硬件极值过流)";
        case FAULT_CODE_OVER_TEMP_FET:                   return "OVER_TEMP_FET (MOS管过热)";
        case FAULT_CODE_OVER_TEMP_MOTOR:                 return "OVER_TEMP_MOTOR (电机过热)";
        case FAULT_CODE_GATE_DRIVER_OVER_VOLTAGE:        return "GATE_DRIVER_OVER_VOLTAGE";
        case FAULT_CODE_GATE_DRIVER_UNDER_VOLTAGE:       return "GATE_DRIVER_UNDER_VOLTAGE";
        case FAULT_CODE_MCU_UNDER_VOLTAGE:               return "MCU_UNDER_VOLTAGE";
        case FAULT_CODE_BOOTING_FROM_WATCHDOG_RESET:     return "BOOTING_FROM_WATCHDOG_RESET";
        case FAULT_CODE_ENCODER_SPI:                     return "ENCODER_SPI (编码器通讯故障)";
        case FAULT_CODE_ENCODER_SINCOS_BELOW_MIN_AMPLITUDE: return "ENCODER_SINCOS_BELOW_MIN_AMPLITUDE";
        case FAULT_CODE_ENCODER_SINCOS_ABOVE_MAX_AMPLITUDE: return "ENCODER_SINCOS_ABOVE_MAX_AMPLITUDE";
        case FAULT_CODE_FLASH_CORRUPTION:                return "FLASH_CORRUPTION";
        case FAULT_CODE_HIGH_OFFSET_CURRENT_SENSOR_1:    return "HIGH_OFFSET_CURRENT_SENSOR_1";
        case FAULT_CODE_HIGH_OFFSET_CURRENT_SENSOR_2:    return "HIGH_OFFSET_CURRENT_SENSOR_2";
        case FAULT_CODE_HIGH_OFFSET_CURRENT_SENSOR_3:    return "HIGH_OFFSET_CURRENT_SENSOR_3";
        case FAULT_CODE_UNBALANCED_CURRENTS:             return "UNBALANCED_CURRENTS (电流不平衡)";
        case FAULT_CODE_BRK:                             return "BRK (制动故障)";
        case FAULT_CODE_RESOLVER_LOT:                    return "RESOLVER_LOT";
        case FAULT_CODE_RESOLVER_DOS:                    return "RESOLVER_DOS";
        case FAULT_CODE_RESOLVER_LOS:                    return "RESOLVER_LOS";
        case FAULT_CODE_FLASH_CORRUPTION_APP_CFG:        return "FLASH_CORRUPTION_APP_CFG";
        case FAULT_CODE_FLASH_CORRUPTION_MC_CFG:         return "FLASH_CORRUPTION_MC_CFG";
        case FAULT_CODE_ENCODER_NO_MAGNET:               return "ENCODER_NO_MAGNET";
        case FAULT_CODE_ENCODER_MAGNET_TOO_STRONG:       return "ENCODER_MAGNET_TOO_STRONG";
        case FAULT_CODE_PHASE_FILTER:                    return "PHASE_FILTER";
        default:                                         return "UNKNOWN_FAULT (未知故障码)";
    }
}
/* USER CODE END 4 */

void Error_Handler(void)
{
  __disable_irq();
  while (1)
  {
  }
}
