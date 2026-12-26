#include <stdlib.h>
#include "debug.h"
#include "player.h"
#include "display.h"
#include "fonts.h"
#include "main.h"

/* Global Variable */
uint8_t volume = 10;
uint8_t folder = 1;
uint8_t folders = 0;
uint16_t track = 0;
uint16_t tracks = 0;

extern uint8_t playerOk;
extern uint8_t playerReady;
extern uint8_t playerSource;
extern uint8_t playerError;
extern onReturn playerOnDone;

extern const uint8_t font8x8[][8];

enum menu_state menuState = MENU_PLAY_MODE;
enum play_mode playMode = PLAY_RANDOM;
enum play_state playState = STOP;
const char playModeStr[][9] = {"Sequence", "~Random~"};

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

  // USART1 TX --> D5
  GPIO_InitTypeDef initUsartTx = {0};
  initUsartTx.GPIO_Pin = GPIO_Pin_5;
  initUsartTx.GPIO_Speed = GPIO_Speed_30MHz;
  initUsartTx.GPIO_Mode = GPIO_Mode_AF_PP;
  GPIO_Init(GPIOD, &initUsartTx);

  // USART1 RX --> D6 */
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
    uint16_t data = USART_ReceiveData(USART1);
    player_rxData(data);
  }
}

/**
 * @brief Display show information
 */
void displayShow() {
  char buff[17];
  uint8_t line[128];

  sprintf(buff, "%cMode:  %s", (menuState == MENU_PLAY_MODE ? '>' : ' '), playModeStr[playMode]);
  text(buff, line);
  display_sendData(0, line, sizeof(line));

  sprintf(buff, "%cFolder:  %2d/ %2d", (menuState == MENU_FOLDER ? '>' : ' '), folder, folders);
  text(buff, line);
  display_sendData(1, line, sizeof(line));

  sprintf(buff, "%cTrack:  %3d/%3d", (menuState == MENU_TRACK ? '>' : ' '), track, tracks);
  text(buff, line);
  display_sendData(2, line, sizeof(line));

  sprintf(buff, "%cVolume: %2d E:%2d", (menuState == MENU_VOLUME ? '>' : ' '), volume, playerError);
  text(buff, line);
  display_sendData(3, line, sizeof(line));

  //sprintf(buff, "R: %1d S: %2d E: %2d", playerReady, playerSource, playerError);
  //text(buff, line);
  //display_sendData(3, line, sizeof(line));
}

/**
 * @brief Scan buttons
 */
void buttonsScan() {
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
 * @brief Callback for OnDone
 * 
 * @return onReturn 
 */
void playerDone(uint16_t doneTrack) {
  if (tracks > 0) {
    switch (playMode) {
      case PLAY_SEQUENCE:
        if (track < tracks) {
          track++;
        } else {
          track = 1;
        }
        break;

      case PLAY_RANDOM:
        //pTrack = (adcRand() % pTracks) + 1;
        track = (rand() % tracks) + 1;
        break;
    }

    player_playFolder(folder, track);
  }
}

/**
 * @brief Play some folder
 * 
 */
void playFolder() {
  tracks = player_getFolderTracks(folder);
  if (tracks > 0) {
    switch (playMode) {
      case PLAY_SEQUENCE:
        track = 1;
        break;

      case PLAY_RANDOM:
        //pTrack = (adcRand() % pTracks) + 1;
        track = (rand() % tracks) + 1;
        break;
    }

    player_playFolder(folder, track);
    playState = PLAY;
  }
}

/**
 * @brief Main function
 */
int main(void) {
  NVIC_PriorityGroupConfig(NVIC_PriorityGroup_1);
  SystemCoreClockUpdate();
  Delay_Init();

#if (DEBUG_PRINT_ENABLE == 1)
#if (SDI_PRINT == SDI_PR_OPEN)
  SDI_Printf_Enable();
#else
  USART_Printf_Init(115200);
#endif
#endif

#if (DEBUG_PRINT_ENABLE == 1)
  printf("SystemClk: %d\r\n", SystemCoreClock);
  printf("ChipID: 0x%08x\r\n", DBGMCU_GetCHIPID());
#endif

  initUSART1();
  initI2C1();
  initADC();
  
  display_init();
  displayShow();

  srand(adcRand());

  playerOnDone = &playerDone;
  
  //player_reset();
  player_waitReady();

  //player_setSource(PLAYER_DEVICE_TF_CARD);

  // Try to get total folders
  folders = player_getFolders();
  
  // if can't get total folders let's calculate
  if (folders == 0) {
    for (uint8_t f = 1; f < FOLDER_MAX; f++) {
      uint16_t t = player_getFolderTracks(f);

      if (t > 0) {
        folders = f;
      } else {
        break;
      }
    }
  }
  
  player_setVolume(volume);

  // Default
  playFolder();
  
  while (1) {
    buttonsScan();

    switch (menuState) {
      case MENU_PLAY_MODE:
        if (buttons[next].pressed > 0) {
          menuState = MENU_FOLDER;
        }
        if (buttons[play].pressed > 0) {
          playFolder();
        }
        if (buttons[up].pressed > 0 || buttons[down].pressed > 0) {
          if (playMode == PLAY_SEQUENCE) {
            playMode = PLAY_RANDOM;
          } else {
            playMode = PLAY_SEQUENCE;
          }
        }
        break;

      case MENU_FOLDER:
        if (buttons[next].pressed > 0) {
          menuState = MENU_TRACK;
        }
        if (buttons[play].pressed > 0) {
          playFolder();
        }
        if (buttons[up].pressed > 0) {
          if (folder < folders) {
            folder++;
          }
        }
        if (buttons[down].pressed > 0) {
          if (folder > FOLDER_MIN) {
            folder--;
          }
        }
        break;
    
      case MENU_TRACK:
        if (buttons[next].pressed > 0) {
          menuState = MENU_VOLUME;
        }
        if (buttons[play].pressed > 0) {
          if (playState == STOP) {
            player_playFolder(folder, track);
            playState = PLAY;
          } else {
            player_stop();
            playState = STOP;
          }
        }
        if (buttons[up].pressed > 0) {
          if (track < tracks) {
            track++;
          }
        }
        if (buttons[down].pressed > 0) {
          if (track > TRACK_MIN) {
            track--;
          }
        }
        break;

      case MENU_VOLUME:
        if (buttons[next].pressed > 0) {
          menuState = MENU_PLAY_MODE;
        }
        if (buttons[play].pressed > 0) {
          if (playState == STOP) {
            player_playFolder(folder, track);
            playState = PLAY;
          } else {
            player_stop();
            playState = STOP;
          }
        }
        if (buttons[up].pressed > 0) {
          if (volume < VOLUME_MAX) {
            volume++;
            player_setVolume(volume);
          }
        }
        if (buttons[down].pressed > 0) {
          if (volume > VOLUME_MIN) {
            volume--;
            player_setVolume(volume);
          }
        }        
        break;
    }

    displayShow();
    Delay_Ms(50);
  }
}
