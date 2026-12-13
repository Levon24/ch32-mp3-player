#include <stdlib.h>
#include "debug.h"
#include "player.h"
#include "display.h"
#include "fonts.h"
#include "main.h"

/* Global Variable */
extern uint8_t rxBuffer[PLAYER_UART_FRAME_SIZE];
extern uint8_t rxPos;
extern uint8_t pReady;
extern uint8_t pDone;
extern uint8_t pOk;
extern uint8_t pSource;
extern uint8_t pReturn;
extern uint16_t pError;

extern uint8_t pFolder;
extern uint8_t pFolders;
extern uint16_t pTrack;
extern uint16_t pTracks;
extern uint16_t pVolume;
extern uint16_t pPlayedTrack;

extern const uint8_t font8x8[][8];

enum menu_state state = MENU_FOLDER;
const uint16_t masks[BUTTONS] = {BUTTON_NEXT, BUTTON_PLAY, BUTTON_UP, BUTTON_DOWN};
_button_t buttons[BUTTONS];

/**
 * @brief Custom rand function
 * 
 * @return uint16_t 
 */
uint16_t adcRand() {
  uint16_t value = 0;

  ADC_RegularChannelConfig(ADC1, 8, 1, ADC_SampleTime_3Cycles);

  for (int i = 0; i < 16; i++) {
    ADC_SoftwareStartConvCmd(ADC1, ENABLE);
    while (!ADC_GetFlagStatus(ADC1, ADC_FLAG_EOC));
    uint16_t v = ADC_GetConversionValue(ADC1);

    value = (value << 1) | (v & 0x01);
  }

  return value;
}

/**
 * @brief Init ADC
 */
void initADC() {
  RCC_ADCCLKConfig(RCC_PCLK2_Div4);

  RCC_APB2PeriphClockCmd(RCC_APB2Periph_ADC1, ENABLE);
  ADC_DeInit(ADC1);

  ADC_InitTypeDef initTypeDef = {0};
  initTypeDef.ADC_Mode = ADC_Mode_Independent;
  initTypeDef.ADC_ScanConvMode = DISABLE;
  initTypeDef.ADC_ContinuousConvMode = DISABLE;
  initTypeDef.ADC_ExternalTrigConv = ADC_ExternalTrigConv_None;
  initTypeDef.ADC_DataAlign = ADC_DataAlign_Right;
  initTypeDef.ADC_NbrOfChannel = 1;
  ADC_Init(ADC1, &initTypeDef);

  ADC_Calibration_Vol(ADC1, ADC_CALVOL_50PERCENT);
  ADC_Cmd(ADC1, ENABLE);

  ADC_ResetCalibration(ADC1);
  while (ADC_GetResetCalibrationStatus(ADC1));

  ADC_StartCalibration(ADC1);
  while (ADC_GetCalibrationStatus(ADC1));
}

/**
 * @brief Setup USART1
 */
void initUSART1() {
  RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOD | RCC_APB2Periph_USART1, ENABLE);

  // USART1 TX --> D.5
  GPIO_InitTypeDef initUsartTx = {0};
  initUsartTx.GPIO_Pin = GPIO_Pin_5;
  initUsartTx.GPIO_Speed = GPIO_Speed_30MHz;
  initUsartTx.GPIO_Mode = GPIO_Mode_AF_PP;
  GPIO_Init(GPIOD, &initUsartTx);

  // USART1 RX --> D.6 */
  GPIO_InitTypeDef initUsartRx = {0};
  initUsartRx.GPIO_Pin = GPIO_Pin_6;
  initUsartRx.GPIO_Mode = GPIO_Mode_IN_FLOATING;
  GPIO_Init(GPIOD, &initUsartRx);

  // USART1
  USART_InitTypeDef initUsart = {0};
  initUsart.USART_BaudRate = 9600;
  initUsart.USART_WordLength = USART_WordLength_8b;
  initUsart.USART_StopBits = USART_StopBits_1;
  initUsart.USART_Parity = USART_Parity_No;
  initUsart.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
  initUsart.USART_Mode = USART_Mode_Tx | USART_Mode_Rx;
  USART_Init(USART1, &initUsart);

  // NVIC
  NVIC_InitTypeDef initNvic = {0};
  initNvic.NVIC_IRQChannel = USART1_IRQn;
  initNvic.NVIC_IRQChannelPreemptionPriority = 0;
  initNvic.NVIC_IRQChannelSubPriority = 0;
  initNvic.NVIC_IRQChannelCmd = ENABLE;
  NVIC_Init(&initNvic);

  USART_ITConfig(USART1, USART_IT_RXNE, ENABLE);
  USART_Cmd(USART1, ENABLE);
}

/**
 * @brief Init I2C1
 */
void initI2C1() {
  // Pins
  RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOC, ENABLE);
  
  GPIO_InitTypeDef initI2C = {0};
  initI2C.GPIO_Pin = GPIO_Pin_1 | GPIO_Pin_2;
  initI2C.GPIO_Mode = GPIO_Mode_AF_OD;
  initI2C.GPIO_Speed = GPIO_Speed_2MHz;
  GPIO_Init(GPIOC, &initI2C);

  GPIO_InitTypeDef initButtons = {0};
  initButtons.GPIO_Pin = GPIO_Pin_3 | GPIO_Pin_4 | GPIO_Pin_5 | GPIO_Pin_6;
  initButtons.GPIO_Mode = GPIO_Mode_IPU;
  initButtons.GPIO_Speed = GPIO_Speed_2MHz;
  GPIO_Init(GPIOC, &initButtons);

  // I2C
  RCC_APB1PeriphClockCmd(RCC_APB1Periph_I2C1, ENABLE);

  I2C_InitTypeDef initTypeDef = {0};
  initTypeDef.I2C_ClockSpeed = DISPLAY_I2C_SPEED;
  initTypeDef.I2C_Mode = I2C_Mode_I2C;
  initTypeDef.I2C_DutyCycle = I2C_DutyCycle_2;
  initTypeDef.I2C_OwnAddress1 = 0x00;
  initTypeDef.I2C_Ack = I2C_Ack_Enable;
  initTypeDef.I2C_AcknowledgedAddress = I2C_AcknowledgedAddress_7bit;
  I2C_Init(I2C1, &initTypeDef);

  I2C_Cmd(I2C1, ENABLE);
}

/**
 * @fn      USART1_IRQHandler
 * @brief   This function handles USART1 global interrupt request.
 */
void USART1_IRQHandler(void) __attribute__((interrupt("WCH-Interrupt-fast")));
void USART1_IRQHandler(void) {
  if (USART_GetITStatus(USART1, USART_IT_RXNE) != RESET) {
    rxBuffer[rxPos] = USART_ReceiveData(USART1);
    if (rxPos == 0 && rxBuffer[rxPos] != PLAYER_UART_START_BYTE) {
      return;
    }
    rxPos++;

    if (rxPos == PLAYER_UART_FRAME_SIZE) {
      player_return();
      rxPos = 0;
    }
  }
}

/**
 * @brief Display show information
 */
void displayShow() {
  char buff[17];
  uint8_t line[128];

  sprintf(buff, "%cFolder:  %2d/ %2d", (state == MENU_FOLDER ? '>' : ' '), pFolder, (pFolders > 0 ? pFolders : FOLDER_MAX));
  text(buff, line);
  display_sendData(0, line, sizeof(line));

  sprintf(buff, "%cTrack:  %3d/%3d", (state == MENU_TRACK ? '>' : ' '), pTrack, (pTracks > 0 ? pTracks : TRACK_MAX));
  text(buff, line);
  display_sendData(1, line, sizeof(line));

  sprintf(buff, "%cVolume: %2d Ok:%1d", (state == MENU_VOLUME ? '>' : ' '), pVolume, pOk);
  text(buff, line);
  display_sendData(2, line, sizeof(line));

  sprintf(buff, "P: %4d E: %5d", pPlayedTrack, pError);
  text(buff, line);
  display_sendData(3, line, sizeof(line));

  //sprintf(buff, "R: %1d, D: %1d, O: %1d", pReady, pDone, pOk);
  //text(buff, line);
  //display_sendData(3, line, sizeof(line));
}

/**
 * @brief Wait for ready
 * 
 * @param timeout 
 * @param ms 
 */
void waitReady(uint8_t timeout, uint8_t ms) {
  for (uint8_t t = 0; t < timeout; t++) {
    if (pReady > 0) {
      return;
    }
    
    Delay_Ms(ms);
  }
}

/**
 * @brief Wait for ok
 * 
 * @param timeout 
 * @param ms 
 */
void waitOk(uint8_t timeout, uint8_t ms) {
  for (uint8_t t = 0; t < timeout; t++) {
    if (pOk > 0) {
      return;
    }
    
    Delay_Ms(ms);
  }
}

/**
 * @brief Wait for return
 * 
 * @param timeout 
 * @param ms 
 */
void waitReturn(uint8_t timeout, uint8_t ms) {
  for (uint8_t t = 0; t < timeout; t++) {
    if (pReturn > 0) {
      return;
    }
    
    Delay_Ms(ms);
  }
}

/**
 * @brief Scan buttons
 */
void buttons_scan() {
  uint16_t pins = GPIO_ReadInputData(GPIOC);

  for (uint8_t p = 0; p < BUTTONS; p++) {
    buttons[p].pressed = 0;

    uint16_t mask = masks[p];
    if ((pins & mask) == 0) {
      buttons[p].cycles++;

      if (buttons[p].cycles > BUTTON_RETRY) {
        buttons[p].pressed = 1;
        buttons[p].cycles = 0;
      }
    } else {
      if (buttons[p].cycles > BUTTON_DELAY) {
        buttons[p].pressed = 1;
        buttons[p].cycles = 0;
      }
    }
  }
}

/**
 * @brief Play some track
 * 
 */
void playRandomTrack() {
  if (pTracks > 0) {
    //pTrack = (adcRand() % pTracks) + 1;
    pTrack = (rand() % pTracks) + 1;

    player_playFolder(pFolder, pTrack);
    //waitOk(70, 20);
  }
}

/**
 * @brief Play some folder
 * 
 */
void playFolder() {
  player_getTotalFolderTracks(pFolder);
  waitReturn(70, 20);

  playRandomTrack();
}

/**
 * @brief Main function
 */
int main(void) {
  NVIC_PriorityGroupConfig(NVIC_PriorityGroup_1);
  SystemCoreClockUpdate();
  Delay_Init();
#if (SDI_PRINT == SDI_PR_OPEN)
  //SDI_Printf_Enable();
#else
  USART_Printf_Init(115200);
#endif
  //printf("SystemClk: %d\r\n", SystemCoreClock);
  //printf("ChipID: %08x\r\n", DBGMCU_GetCHIPID());

  initUSART1();
  initI2C1();
  initADC();
  
  display_init();
  displayShow();

  srand(adcRand());

  //player_reset();
  //Delay_Ms(PLAYER_BOOT_DELAY);
  waitReady(200, 50);

  player_setSource(PLAYER_DEVICE_TF_CARD);
  waitOk(200, 50);

  //player_getTotalFolders();
  //waitReturn(200, 50);
  for (uint8_t f = 1; f < FOLDER_MAX; f++) {
    player_getTotalFolderTracks(f);
    waitReturn(100, 20);

    if (pReturn > 0) {
      pFolders = f;
    } else {
      break;
    }
  }

  player_setVolume(5);
  waitOk(70, 20);

  // Default
  pFolder = 2;
  playFolder();
  
  //player_repeatAll(1);
  while (1) {
    buttons_scan();

    switch (state) {
      case MENU_FOLDER:
        if (buttons[next].pressed > 0) {
          state = MENU_TRACK;
        }
        if (buttons[up].pressed > 0) {
          if (pFolder < (pFolders > 0 ? pFolders : FOLDER_MAX)) {
            pFolder++;
          }
          playFolder();
        }
        if (buttons[down].pressed > 0) {
          if (pFolder > FOLDER_MIN) {
            pFolder--;
          }
          playFolder();
        }
        break;
    
      case MENU_TRACK:
        if (buttons[next].pressed > 0) {
          state = MENU_VOLUME;
        }
        if (buttons[up].pressed > 0) {
          if (pTrack < TRACK_MAX) {
            pTrack++;
          }
          player_playFolder(pFolder, pTrack);
        }
        if (buttons[down].pressed > 0) {
          if (pTrack > TRACK_MIN) {
            pTrack--;
          }
          player_playFolder(pFolder, pTrack);
        }
        break;

      case MENU_VOLUME:
        if (buttons[next].pressed > 0) {
          state = MENU_FOLDER;
        }
        if (buttons[up].pressed > 0) {
          if (pVolume < VOLUME_MAX) {
            pVolume++;
          }
          waitOk(70, 20);
          player_setVolume(pVolume);
        }
        if (buttons[down].pressed > 0) {
          if (pVolume > VOLUME_MIN) {
            pVolume--;
          }
          waitOk(70, 20);
          player_setVolume(pVolume);
        }        
        break;
    }

    if (pDone == 1) {
      playRandomTrack();
    }

    displayShow();
    Delay_Ms(50);
  }
}
