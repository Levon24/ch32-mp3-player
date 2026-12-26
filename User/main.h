#ifndef _MAIN_H
#define _MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

#define FOLDER_MIN  1
#define FOLDER_MAX  99
#define TRACK_MIN   1
#define TRACK_MAX   999
#define VOLUME_MIN  0
#define VOLUME_MAX  30

#define BUTTONS       4
#define BUTTON_NEXT   GPIO_Pin_3
#define BUTTON_PLAY   GPIO_Pin_4
#define BUTTON_UP     GPIO_Pin_5
#define BUTTON_DOWN   GPIO_Pin_6
#define BUTTON_RETRY  3
#define BUTTON_DELAY  0

enum menu_state {
  MENU_PLAY_MODE,
  MENU_FOLDER,
  MENU_TRACK,
	MENU_VOLUME,
};

enum play_mode {
  PLAY_SEQUENCE,
  PLAY_RANDOM
};

enum play_state {
  STOP,
  PLAY
};

enum _button {
  next,
	play,
  up,
  down
};

typedef struct {
  uint8_t cycles;
  uint8_t pressed;
} _button_t;


#ifdef __cplusplus
}
#endif

#endif
