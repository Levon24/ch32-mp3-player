#include <stdio.h>
#include <ch32v00x.h>
#include <string.h>
#include "debug.h"
#include "mh2024k.h"

uint8_t rxBuffer[MH2024K_UART_FRAME_SIZE];
uint8_t txBuffer[MH2024K_UART_FRAME_SIZE];

uint8_t rxPos = 0;

uint8_t playerReady = 0;
uint8_t playerSource = 0;
uint8_t playerError = 0;
uint8_t playerOk = 0;
uint8_t playerDone = 0;
uint8_t playerCommand = 0;
uint16_t playerValue = 0;

/**
 * @brief Read data from player
 * Read MP3 player command feedback
 * NOTE:
 *  - command feedback timeout 100msec(YX5200/AAxxxx)..350msec(GD3200B/MH2024K)
 *  - DFPlayer RX data frame format:
 *     0      1    2    3    4    5   6   7     8     9-byte
 *     START, VER, LEN, CMD, ACK, DH, DL, SUMH, SUML, END
 */
void player_read() {
  uint8_t cmd = rxBuffer[3];
  uint16_t value = (((uint16_t) rxBuffer[5]) << 8) | rxBuffer[6];
#if (DEBUG_PRINT_ENABLE == 1)
  printf("Return cmd: 0x%02x, val: 0x%04x\r\n", cmd, value);
#endif

  switch (cmd) {
    case MH2024K_RETURN_CODE_DONE:
      playerDone = 1;
      break;
  
    case MH2024K_RETURN_CODE_READY:
      playerReady = 1;
      playerSource = value;
      break;

    case MH2024K_RETURN_ERROR:
      playerError = value;
      break;
    
    case MH2024K_RETURN_CODE_OK_ACK:
      playerOk = 1;
      break;
/*
    case MH2024K_GET_FOLDER_FILES:
      playerTracks = value;
      break;

    case MH2024K_GET_FOLDERS:
      playerFolders = value;
      break;
*/
    default:
      playerCommand = cmd;
      playerValue = value;
      break;
  }
}

/**
 * @brief UART data from chip
 * 
 * @param data 
 */
void player_rxData(uint8_t data) {
  if (rxPos == 0 && data != MH2024K_UART_START_BYTE) {
    return;
  }

  rxBuffer[rxPos] = data;
  rxPos++;

  if (rxPos == MH2024K_UART_FRAME_SIZE || data == MH2024K_UART_END_BYTE) {
    rxPos = 0;
    player_read();
  }
}

/**
 * @brief Send data to player
 * Send data via Serial port
 *   NOTE:
 *   - DFPlayer TX data frame format:
 *     0      1    2    3    4    5   6   7     8     9-byte
 *     START, VER, LEN, CMD, ACK, DH, DL, SUMH, SUML, END
 *            -------- checksum --------
 */
void player_write(uint8_t cmd, uint8_t ack, uint8_t high, uint8_t low) {
  txBuffer[0] = MH2024K_UART_START_BYTE;
  txBuffer[1] = MH2024K_UART_VERSION;
  txBuffer[2] = MH2024K_UART_DATA_LEN;
  txBuffer[3] = cmd;
  txBuffer[4] = ack;
  txBuffer[5] = high;
  txBuffer[6] = low;

  int16_t checksum = 0x0000 - txBuffer[1] - txBuffer[2] - txBuffer[3] - txBuffer[4] - txBuffer[5] - txBuffer[6];
  
  txBuffer[7] = checksum >> 8;
  txBuffer[8] = checksum;
  txBuffer[9] = MH2024K_UART_END_BYTE;

  for (uint8_t pos = 0; pos < MH2024K_UART_FRAME_SIZE; pos++) {
    USART_SendData(USART1, txBuffer[pos]);
    while (USART_GetFlagStatus(USART1, USART_FLAG_TXE) == RESET) {
      /* waiting for sending finish */
    }
  }
}

/**
 * @brief Waiting for player is Ready
 * 
 */
void player_waitReady() {
  for (uint8_t t = 0; t < MH2024K_WAIT_RESET_TICKS; t++) {
    if (playerReady > 0) {
      return;
    }

    Delay_Ms(MH2024K_WAIT_TICK_MS);
  }
}

/**
 * @brief Play next track in chronological order
 * NOTE:
 *  - files in the root must start with 4 decimal digits with leading zeros
 *  - example: SD_ROOT/0001 - My favorite song.mp3
 *  - don¡¯t copy 0003.mp3 & then 0001.mp3, because 0003.mp3 will be played first
 */
void player_playNext() {
  player_write(MH2024K_PLAY_NEXT, 0, 0, 0);
  playerDone = 0;
  Delay_Ms(MH2024K_WAIT_CMD_MS);
}

/**
 * @brief Play previous track in chronological order
 * NOTE:
 *  - files in the root must start with 4 decimal digits with leading zeros
 *  - example: SD_ROOT/0001 - My favorite song.mp3
 *  - don¡¯t copy 0003.mp3 & then 0001.mp3, because 0003.mp3 will be played first
 */
void player_playPrevious() {
  player_write(MH2024K_PLAY_PREVIOUS, 0, 0, 0);
  playerDone = 0;
  Delay_Ms(MH2024K_WAIT_CMD_MS);
}

/**
 * @brief Play tracks by number, sorted in chronological order (1-3000/9999)
 * NOTE:
 *  - files in the root must start with 4 decimal digits with leading zeros
 *  - example: SD_ROOT/0001 - My favorite song.mp3
 *  - don¡¯t copy 0003.mp3 & then 0001.mp3, because 0003.mp3 will be played first
 */
void player_playTrack(uint16_t track) {
  player_write(MH2024K_PLAY_TRACK, 0, (track >> 8), track);
  playerDone = 0;
  Delay_Ms(MH2024K_WAIT_CMD_MS);
}


/**
 * @brief Increase volume
 */
void player_volumeUp() {
  player_write(MH2024K_SET_VOLUME_UP, 0, 0, 0);
  Delay_Ms(MH2024K_WAIT_CMD_MS);
}

/**
 * @brief Decrease volume
 */
void player_volumeDown() {
  player_write(MH2024K_SET_VOLUME_DOWN, 0, 0, 0);
  Delay_Ms(MH2024K_WAIT_CMD_MS);
}

/**
 * @brief Specify volume
 * NOTE: Volume level: 0-30
 */
void player_setVolume(uint8_t volume) {
  player_write(MH2024K_SET_VOLUME, 0, 0, volume);
  Delay_Ms(MH2024K_WAIT_CMD_MS);
}

/**
 * @brief Specify equalizer (0/1/2/3/4/5)
 * NOTE: 0:Normal/1:Pop/2:Rock/3:Jazz/4:Classic/5:Bass
 */
void player_setEqualizer(uint8_t preset) {
  player_write(MH2024K_SET_EQUALIZER, 0, 0, preset);
  Delay_Ms(MH2024K_WAIT_CMD_MS);
}

/**
 * @brief Specify single repeat playback (Tracks 0001-3000/9999)
 * NOTE:
 *	- command does't work when module is paused or stopped
 *	- don¡¯t copy 0003.mp3 & then 0001.mp3, because 0003.mp3 will be played first
 */
void player_repeatTrack(uint16_t track) {
  player_write(MH2024K_REPEATE_TRACK, 0, (track >> 8), track);
  playerDone = 0;
  Delay_Ms(MH2024K_WAIT_CMD_MS);
}

/**
 * @brief Specify playback of a device (0/1) (0:USB/1:SD)
 * NOTE:
 *	- source:
 *  	- 1=USB-Disk
 *  	- 2=TF-Card
 *  	- 3=Aux
 *  	- 4=sleep (for YX5200)/NOR-Flash (for GD3200)
 *  	- 5=NOR-Flash
 *  	- 6=Sleep
 *	- source 3..6 may not be supported by some modules!!!
 *
 *	- module automatically detect source if source is on-line
 *	- module automatically enter standby after setting source
 *	- this command interrupt playback!!!
 *	- wait 200ms to select source
 */
void player_setSource(uint8_t source) {
  player_write(MH2024K_SET_SOURCE, 0, 0, source);
  playerDone = 0;
  Delay_Ms(MH2024K_WAIT_CMD_MS);
}

/**
 * @brief Set Sleep
 * NOTE:
 * 	- standby not the same as sleep mode
 *  - use "wakeup()" to exit standby
 *  - module does't respond to any playback commands in standby mode, other commands OK
 *  - looks like does nothing, consumption before & after command 24mA
 */
void player_setSleepMode() {
  player_write(MH2024K_SET_SLEEP_MODE, 0, 0, 0);
  Delay_Ms(MH2024K_WAIT_CMD_MS);
}

/**
 * @brief Set Normal mode, N/A (Reserved)
 * NOTE:
 * 	- standby not the same as sleep mode
 *  - use "wakeup()" to exit standby
 *  - module does't respond to any playback commands in standby mode, other commands OK
 *  - looks like does nothing, consumption before & after command 24mA
 */
void player_setNormalMode() {
  player_write(MH2024K_SET_NORMAL_MODE, 0, 0, 0);
  Delay_Ms(MH2024K_WAIT_CMD_MS);
}

/**
 * @brief Reset all settings to factory default
 * NOTE:
 *  - wait for player to boot, 1.5sec..3sec depends on SD-card size
 */
void player_reset() {
  player_write(MH2024K_RESET, 0, 0, 0);
  playerReady = 0;
  playerDone = 0;
  player_waitReady();
}

/**
 * @brief Resume playing current track, after pause or stop
 */
void player_play() {
  player_write(MH2024K_PLAY, 0, 0, 0);
  Delay_Ms(MH2024K_WAIT_CMD_MS);
}

/**
 * @brief Pause current track
 */
void player_pause() {
  player_write(MH2024K_PAUSE, 0, 0, 0);
  Delay_Ms(MH2024K_WAIT_CMD_MS);
}

/**
 * @brief Specify playback a track in a folder
 * NOTE:
 *  - folder name must be 01..99
 *  - up to 001..255 songs in each folder
 */
void player_playFolder(uint8_t folder, uint8_t track) {
  player_write(MH2024K_PLAY_FOLDER, 0, folder, track);
  Delay_Ms(MH2024K_WAIT_CMD_MS);
}

/**
 * @brief Audio amplification setting (MSB=1:amplifying on, LSB:set gain 0-31)
 * NOTE:
 *  - HD-byte value, 0x01=enable gain & 0x00=disable gain
 *  - LD-byte value, 0..31=gain
 *
 *  - feature may not be supported by some modules!!!
 */
void player_setDacGain(uint8_t enable, uint8_t gain) {
  player_write(MH2024K_SET_DAC_GAIN, 0, enable, gain);
  Delay_Ms(MH2024K_WAIT_CMD_MS);
}

/**
 * @brief Repeat playback all files in chronological order until it receives stop or pause command
 * NOTE:
 *  - 0x00=stop repeat playback & 0x01=start repeat playback
 *  - command does't work when module is paused or stopped
 *  - any playback command will switch back to normal playback mode
 *
 *  - files in the root must start with 4 decimal digits with leading zeros
 *   - example: SD_ROOT/0001 - My favorite song.mp3
 *  - don¡¯t copy 0003.mp3 & then 0001.mp3, because 0003.mp3 will be played first
 */
void player_repeatAll(uint8_t enable) {
  player_write(MH2024K_REPEAT_ALL, 0, 0, enable);
  playerDone = 0;
  Delay_Ms(MH2024K_WAIT_CMD_MS);
}

/**
 * @brief Specify playback of folder named ¡°MP3¡±
 * NOTE:
 *  - folder name must be "mp3" or "MP3"
 *  - up to 0001..9999 songs in each folder
 *
 *  - files in folder must start with 4 decimal digits with leading zeros
 *   - example: SD_ROOT/mp3/0001 - My favorite song.mp3
 *  - module speed will decrease as the folder gets bigger, place no more than 3000 tracks to keep the speed
 */
void player_playMp3Folder(uint16_t track) {
  player_write(MH2024K_PLAY_MP3_FOLDER, 0, (track >> 8), track);
  playerDone = 0;
  Delay_Ms(MH2024K_WAIT_CMD_MS);
}

/**
 * @brief Interrupt current track & play specific track number from "advert" folder, than resume current track
 * NOTE:
 *  - folder name must be "advert" or "ADVERT"
 *  - up to 0001..9999 songs in each folder
 *  - command does't work when module is paused or stopped
 *
 *  - files in folder must start with 4 decimal digits with leading zeros
 *   - example: SD_ROOT/advert/0001 - My favorite song.mp3
 */
void player_playAdvertFolder(uint16_t track) {
  player_write(MH2024K_PLAY_ADVERT_FOLDER, 0, (track >> 8), track);
  playerDone = 0;
  Delay_Ms(MH2024K_WAIT_CMD_MS);
}

/**
 * @brief Play specific track number from folder, if you need more than 256 tracks in a folder
 * NOTE:
 *  - folder name must be 01..15
 *  - up to 0001..3000 songs in each folder
 *  - feature may not be supported by some modules!!!
 *
 *  - files in folder must start with 4 decimal digits with leading zeros
 *   - example: SD_ROOT/01/0001 - My favorite song.mp3
 */
void player_play3000Folder(uint16_t track) {
  player_write(MH2024K_PLAY_3000_FOLDER, 0, (track >> 8), track);
  playerDone = 0;
  Delay_Ms(MH2024K_WAIT_CMD_MS);
}

/**
 * @brief Stop interrupting current track while playing track from "advert" folder
 * NOTE:
 *  - see playAdvertFolder() for details
 */
void player_stopAdvertFolder() {
  player_write(MH2024K_STOP_ADVERT_FOLDER, 0, 0, 0);
  Delay_Ms(MH2024K_WAIT_CMD_MS);
}

/**
 * @brief Stop playing current track
 * NOTE:
 *  - always call stop() after pause(), otherwise a new track from another folder won't play
 */
void player_stop() {
  player_write(MH2024K_STOP, 0, 0, 0);
  Delay_Ms(MH2024K_WAIT_CMD_MS);
}

/**
 * @brief Specify repeat playback of a folder
 * NOTE:
 *  - up to 01..99 folder
 *  - command does't work when module is paused or stopped
 *  - any playback command will switch back to normal playback mode
 *  - folder must start with 2 decimal digits with leading zeros
 */
void player_repeatFolder(uint8_t folder) {
  player_write(MH2024K_REPEAT_FOLDER, 0, 0, folder);
  playerDone = 0;
  Delay_Ms(MH2024K_WAIT_CMD_MS);
}

/**
 * @brief Play all tracks in random order
 * NOTE:
 *  - any playback command will switch back to normal playback mode ??
 */
void player_randomAll() {
  player_write(MH2024K_RANDOM_ALL_FILES, 0, 0, 0);
  playerDone = 0;
  Delay_Ms(MH2024K_WAIT_CMD_MS);
}

/**
 * @brief Loop currently played track
 * NOTE:
 *  - 0=stop repeating, 1=repeat currently played file
 *  - command does't work when module is paused or stopped
 *  - any playback command will switch back to normal playback mode
 */
void player_repeatCurrentTrack(uint8_t repeat) {
  player_write(MH2024K_LOOP_CURRENT_TRACK, 0, 0, repeat);
  playerDone = 0;
  Delay_Ms(MH2024K_WAIT_CMD_MS);
}

/**
 * @brief Enable/disable DAC, aka mute/unmute
 * NOTE:
 *  - 1=enable, 0=disable/high resistance
 *  - DAC is turned on by default after boot or reset
 */
void player_enableDac(uint8_t enable) {
  player_write(MH2024K_SET_DAC, 0, 0, enable);
  Delay_Ms(MH2024K_WAIT_CMD_MS);
}

/**
 * @brief Get response for query command
 * 
 * @return uint16_t 
 */
uint16_t player_getResponse(uint8_t command) {
  playerCommand = 0;
  playerError = 0;

  for (uint8_t t = 0; t < MH2024K_WAIT_QUERY_TICKS; t++) {
    if (playerCommand == command) {
      return playerValue;
    }
    if (playerError > 0) {
      return 0;
    }

    Delay_Ms(MH2024K_WAIT_TICK_MS);
  }

  return 0;
}

/**
 * @brief getStatus()

    Get current module status

    NOTE:
    - this command does't interrupt current playback

    - module response:
    - 7E FF 06 42 00 yy xx zz ww EF
      - yy=01 USB, yy=02 TF-card (for YX5200 chip, YX5300 chip or JL AAxxxx chip from Jieli only)
        - xx=00 stop 
        - xx=01 playing
        - xx=02 pause
      - yy=00
        - xx=00 stop (for GD3200B chip only)
        - xx=01 playing (for GD3200B chip only)
        - xx=02 standby/sleep
 * 
 * @return uint8_t 
 */
uint16_t player_getStatus() {
  player_write(MH2024K_GET_STATUS, 0, 0, 0);

  return player_getResponse(MH2024K_GET_STATUS);
}

/**
 * Get total number of tracks in folder
 * NOTE:
 *  - this command interrupt current playback!!!
 *  - return "0" on communication error
 */
uint16_t player_getFolderTracks(uint8_t folder) {
  player_write(MH2024K_GET_FOLDER_FILES, 0, 0, folder);

  return player_getResponse(MH2024K_GET_FOLDER_FILES);
}

/**
 * @brief getVolume()

    Get current volume

    NOTE:
    - volume range 0..30
    - this command does't interrupt current playback
    - return "0" on communication error
 *
 * @return uint8_t 
 */
uint8_t player_getVolume() {
  player_write(MH2024K_GET_VOLUME, 0, 0, 0);

  return player_getResponse(MH2024K_GET_VOLUME);
}

/**
 * @brief getEqualizer()

    Get current Equalizer

    NOTE:
    - 0=Off, 1=Pop, 2=Rock, 3=Jazz, 4=Classic, 5=Bass
    - this command does't interrupt current playback
    - feature may not be supported by some modules!!!
    - return "0" on communication error
 * 
 * @return uint8_t 
 */
uint8_t player_getEqualizer() {
  player_write(MH2024K_GET_EQUALIZER, 0, 0, 0);

  return player_getResponse(MH2024K_GET_EQUALIZER);
}

/**
 * @brief getPlayMode()

    Get current play mode

    NOTE:
    - 0=loop all, 1=loop folder, 2=loop track, 3=random, 4=disable
    - this command does't interrupt current playback
    - feature may not be supported by some modules!!!
    - return "0" on communication error
 * 
 * @return uint8_t 
 */
uint8_t player_getPlayMode() {
  player_write(MH2024K_GET_PLAY_MODE, 0, 0, 0);

  return player_getResponse(MH2024K_GET_PLAY_MODE);
}

/**
 * @brief getVersion()

    Get software version

    NOTE:
    - my JL AAxxxx chip return 0x08
    - my GD3200B chip return
      - 0A 77 77 77 2E 67 64 6B 65 6A 69 2E 63 6F 6D 0A  .www.gdkeji.com.
        47 44 33 32 30 30 42 2D 56 34 2E 30 0A 32 30 32  GD3200B-V4.0.202
        30 2D 31 31 2D 32 35 20 32 32 3A 30 31 0A        0-11-25 22:01. 

    - this command does't interrupt current playback
    - return "0" on communication error
 * 
 * @return uint16_t 
 */
uint16_t player_getVerion() {
  player_write(MH2024K_GET_VERSION, 0, 0, 0);

  //TODO: parse GD3200B version
  return player_getResponse(MH2024K_GET_VERSION);
}

/**
 * @brief getTotalTracksUSB()

    Get total number of tracks on USB-Disk

    NOTE:
    - this command interrupt current playback!!!
    - return "0" on communication error
 * 
 * @return uint16_t 
 */
uint16_t player_getUsbFiles() {
  player_write(MH2024K_GET_USB_FILES, 0, 0, 0);

  return player_getResponse(MH2024K_GET_USB_FILES);
}

/**
 * @brief getTotalTracksSD()

    Get total number of tracks on TF-Card 

    NOTE:
    - return number even if SD-card is removed
    - this command interrupt current playback!!!
    - return "0" on communication error
 * 
 * @return uint16_t 
 */
uint16_t player_getTfFiles() {
  player_write(MH2024K_GET_TF_FILES, 0, 0, 0);

  return player_getResponse(MH2024K_GET_TF_FILES);
}

/**
 * @brief getTotalTracksSD()

    Get total number of tracks on TF-Card 

    NOTE:
    - return number even if SD-card is removed
    - this command interrupt current playback!!!
    - return "0" on communication error
 * 
 * @return uint16_t 
 */
uint16_t player_getFlashFiles() {
  player_write(MH2024K_GET_FLASH_FILES, 0, 0, 0);

  return player_getResponse(MH2024K_GET_FLASH_FILES);
}

/**
 * @brief getTrackUSB()

    Get currently playing track number on USB-Disk

    NOTE:
    - return track number while track is playing
    - this command does't interrupt current playback
    - return "0" on communication error
 * 
 * @return uint16_t 
 */
uint16_t player_getUsbTrack() {
  player_write(MH2024K_GET_USB_TRACK, 0, 0, 0);

  return player_getResponse(MH2024K_GET_USB_TRACK);
}

/**
 * @brief getTrackSD()

    Get currently playing track number on TF-Card

    NOTE:
    - return track number while track is playing
    - this command does't interrupt current playback
    - return "0" on communication error
 * 
 * @return uint16_t 
 */
uint16_t player_getTfTrack() {
  player_write(MH2024K_GET_TF_TRACK, 0, 0, 0);

  return player_getResponse(MH2024K_GET_TF_TRACK);
}

/**
 * @brief getTrackNORFlash()

    Get currently playing track number on NOR-Flash

    NOTE:
    - feature may not be supported by some modules!!!
    - return "0" on communication error
 * 
 * @return uint16_t 
 */
uint16_t player_getFlashTrack() {
  player_write(MH2024K_GET_FLASH_TRACK, 0, 0, 0);

  return player_getResponse(MH2024K_GET_FLASH_TRACK);
}

/**
 * Get total number of root folders in current source
 * NOTE:
 *  - only work with USB-Disk & TF-card!!!
 *  - this command interrupt current playback!!!
 *  - feature may not be supported by some modules!!!
 *  - return "0" on communication error
 *
 *  - my module doesn't support this command, 1-st time it returns 0x04 & 2-nd time 0x07 than stop play
 */
uint8_t player_getFolders() {
  player_write(MH2024K_GET_FOLDERS, 0, 0, 0);

  return player_getResponse(MH2024K_GET_FOLDERS);
}
