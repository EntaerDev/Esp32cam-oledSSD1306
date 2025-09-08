#ifndef CAMERA_CONFIG_H
#define CAMERA_CONFIG_H

// Configurações da câmera ESP32-CAM
#define PWDN_GPIO_NUM     32
#define RESET_GPIO_NUM    -1
#define XCLK_GPIO_NUM      0
#define SIOD_GPIO_NUM     26
#define SIOC_GPIO_NUM     27
#define Y9_GPIO_NUM       35
#define Y8_GPIO_NUM       34
#define Y7_GPIO_NUM       39
#define Y6_GPIO_NUM       36
#define Y5_GPIO_NUM       21
#define Y4_GPIO_NUM       19
#define Y3_GPIO_NUM       18
#define Y2_GPIO_NUM        5
#define VSYNC_GPIO_NUM    25
#define HREF_GPIO_NUM     23
#define PCLK_GPIO_NUM     22

// // Configurações de qualidade da imagem
// #define FRAMESIZE_QQVGA    // 160x120
// #define FRAMESIZE_QVGA     // 320x240
// #define FRAMESIZE_VGA      // 640x480
// #define FRAMESIZE_SVGA     // 800x600
// #define FRAMESIZE_XGA      // 1024x768
// #define FRAMESIZE_SXGA     // 1280x1024
// #define FRAMESIZE_UXGA     // 1600x1200

// Configurações de qualidade JPEG
#define JPEG_QUALITY 80    // Qualidade JPEG (0-100)

// Configurações do LED Flash
#define FLASH_LED_PIN 4

// Configurações do SD Card (se disponível)
#define SD_CS_PIN 13

#endif // CAMERA_CONFIG_H 