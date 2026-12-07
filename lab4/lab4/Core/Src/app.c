#include "app.h"
#include "main.h"
#include "cmsis_os.h"
#include "oled.h"
#include "fonts.h"
#include "eeprom_mcp79411.h"
#include <string.h>

extern osMessageQId uartRxQueueHandle;
extern osMutexId    i2cMutexHandle;
extern I2C_HandleTypeDef  hi2c1;
extern UART_HandleTypeDef huart6;

#define CMD_LINE_MAX  64

static uint8_t s_rx_byte;
static uint8_t s_segment_data[EEPROM_SEGMENT_SIZE];
static uint8_t s_active_segment = 0;
static uint8_t s_eeprom_ok = 0;

static const char HEXC[] = "0123456789ABCDEF";

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART6) {
        osMessagePut(uartRxQueueHandle, (uint32_t)s_rx_byte, 0);
        HAL_UART_Receive_IT(&huart6, &s_rx_byte, 1);
    }
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART6) {
        __HAL_UART_CLEAR_OREFLAG(huart);
        HAL_UART_Receive_IT(&huart6, &s_rx_byte, 1);
    }
}

static void uart_send(const char *s)
{
    HAL_UART_Transmit(&huart6, (uint8_t *)s, (uint16_t)strlen(s), 100);
}

static int hex_nibble(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

static void publish_segment(uint8_t seg, const uint8_t *data)
{
    taskENTER_CRITICAL();
    memcpy(s_segment_data, data, EEPROM_SEGMENT_SIZE);
    s_active_segment = seg;
    taskEXIT_CRITICAL();
}

static void send_segment_hex(uint8_t seg, const uint8_t *data)
{
    char buf[8 + EEPROM_SEGMENT_SIZE * 3 + 2];
    int n = 0;
    buf[n++] = 'S'; buf[n++] = 'E'; buf[n++] = 'G'; buf[n++] = ' ';
    if (seg >= 10) buf[n++] = (char)('0' + seg / 10);
    buf[n++] = (char)('0' + seg % 10);
    buf[n++] = ':';
    for (int i = 0; i < EEPROM_SEGMENT_SIZE; i++) {
        buf[n++] = ' ';
        buf[n++] = HEXC[data[i] >> 4];
        buf[n++] = HEXC[data[i] & 0x0F];
    }
    buf[n++] = '\n';
    buf[n] = '\0';
    uart_send(buf);
}

static const char *parse_uint(const char *p, int *out)
{
    if (*p < '0' || *p > '9') return NULL;
    int v = 0;
    while (*p >= '0' && *p <= '9') {
        v = v * 10 + (*p - '0');
        if (v > 1000) return NULL;
        p++;
    }
    *out = v;
    return p;
}

static void process_command(const char *cmd)
{
    uint8_t data[EEPROM_SEGMENT_SIZE];
    uint8_t ok;
    int seg;

    if (strcmp(cmd, "PING") == 0) { uart_send("PONG\n"); return; }

    if (strncmp(cmd, "READ ", 5) == 0) {
        if (!parse_uint(cmd + 5, &seg) || seg >= EEPROM_SEGMENT_COUNT) {
            uart_send("ERR seg\n"); return;
        }
        osMutexWait(i2cMutexHandle, osWaitForever);
        ok = eeprom_read_segment(&hi2c1, (uint8_t)seg, data);
        osMutexRelease(i2cMutexHandle);
        if (!ok) { uart_send("ERR i2c\n"); return; }
        publish_segment((uint8_t)seg, data);
        send_segment_hex((uint8_t)seg, data);
        return;
    }

    if (strncmp(cmd, "WRITE ", 6) == 0) {
        const char *p = parse_uint(cmd + 6, &seg);
        if (!p || *p != ' ') { uart_send("ERR args\n"); return; }
        p++;
        if (seg >= EEPROM_SEGMENT_COUNT || strlen(p) != EEPROM_SEGMENT_SIZE * 2) {
            uart_send("ERR seg/len\n"); return;
        }
        for (int i = 0; i < EEPROM_SEGMENT_SIZE; i++) {
            int hi = hex_nibble(p[i * 2]);
            int lo = hex_nibble(p[i * 2 + 1]);
            if (hi < 0 || lo < 0) { uart_send("ERR hex\n"); return; }
            data[i] = (uint8_t)((hi << 4) | lo);
        }
        osMutexWait(i2cMutexHandle, osWaitForever);
        ok = eeprom_write_segment(&hi2c1, (uint8_t)seg, data);
        osMutexRelease(i2cMutexHandle);
        if (!ok) { uart_send("ERR i2c\n"); return; }
        publish_segment((uint8_t)seg, data);
        send_segment_hex((uint8_t)seg, data);
        return;
    }

    if (strncmp(cmd, "ERASE ", 6) == 0) {
        if (!parse_uint(cmd + 6, &seg) || seg >= EEPROM_SEGMENT_COUNT) {
            uart_send("ERR seg\n"); return;
        }
        osMutexWait(i2cMutexHandle, osWaitForever);
        ok = eeprom_erase_segment(&hi2c1, (uint8_t)seg);
        osMutexRelease(i2cMutexHandle);
        if (!ok) { uart_send("ERR i2c\n"); return; }
        memset(data, 0xFF, sizeof(data));
        publish_segment((uint8_t)seg, data);
        send_segment_hex((uint8_t)seg, data);
        return;
    }

    uart_send("ERR unknown\n");
}

static void oled_hw_reset(void)
{
    uint8_t b[2];
    b[0] = 0x03; b[1] = 0xFE; HAL_I2C_Master_Transmit(&hi2c1, 0xE0, b, 2, 100);
    b[0] = 0x01; b[1] = 0x01; HAL_I2C_Master_Transmit(&hi2c1, 0xE0, b, 2, 100);
    osDelay(2);
    b[0] = 0x01; b[1] = 0x00; HAL_I2C_Master_Transmit(&hi2c1, 0xE0, b, 2, 100);
    osDelay(2);
    b[0] = 0x01; b[1] = 0x01; HAL_I2C_Master_Transmit(&hi2c1, 0xE0, b, 2, 100);
    osDelay(20);
}

static void render_frame(uint8_t seg, const uint8_t *data,
                         uint32_t counter, uint32_t fps)
{
    char s[16];

    oled_Fill(Black);

    if (!s_eeprom_ok) {
        oled_SetCursor(0, 0);
        oled_WriteString("EEPROM", Font_11x18, White);
        oled_SetCursor(0, 22);
        oled_WriteString("NOT FOUND", Font_11x18, White);
    } else {
        s[0] = 'S'; s[1] = 'E'; s[2] = 'G'; s[3] = ' ';
        int n = 4;
        if (seg >= 10) s[n++] = (char)('0' + seg / 10);
        s[n++] = (char)('0' + seg % 10);
        s[n] = '\0';
        oled_SetCursor(0, 0);
        oled_WriteString(s, Font_7x10, White);

        for (int row = 0; row < 4; row++) {
            const uint8_t *d = &data[row * 4];
            int k = 0;
            for (int i = 0; i < 4; i++) {
                s[k++] = HEXC[d[i] >> 4];
                s[k++] = HEXC[d[i] & 0x0F];
                if (i < 3) s[k++] = ' ';
            }
            s[k] = '\0';
            oled_SetCursor(0, 12 + row * 10);
            oled_WriteString(s, Font_7x10, White);
        }
    }

    s[0] = (char)('0' + counter / 10);
    s[1] = (char)('0' + counter % 10);
    s[2] = '\0';
    oled_SetCursor(OLED_WIDTH - 15, 0);
    oled_WriteString(s, Font_7x10, White);

    if (fps > 99) fps = 99;
    s[0] = 'F';
    s[1] = (char)('0' + fps / 10);
    s[2] = (char)('0' + fps % 10);
    s[3] = '\0';
    oled_SetCursor(OLED_WIDTH - 22, 54);
    oled_WriteString(s, Font_7x10, White);
}

void App_DisplayTask(void)
{
    uint8_t  data[EEPROM_SEGMENT_SIZE];
    uint8_t  seg;
    uint32_t counter = 0, frames = 0, fps = 0;

    osMutexWait(i2cMutexHandle, osWaitForever);
    oled_hw_reset();
    oled_Init();
    s_eeprom_ok = eeprom_init(&hi2c1);
    if (s_eeprom_ok) {
        eeprom_read_segment(&hi2c1, 0, s_segment_data);
        s_active_segment = 0;
    }
    osMutexRelease(i2cMutexHandle);

    HAL_UART_Receive_IT(&huart6, &s_rx_byte, 1);

    uint32_t t_sec = osKernelSysTick();

    for (;;) {
        taskENTER_CRITICAL();
        memcpy(data, s_segment_data, sizeof(data));
        seg = s_active_segment;
        taskEXIT_CRITICAL();

        render_frame(seg, data, counter, fps);

        osMutexWait(i2cMutexHandle, osWaitForever);
        oled_UpdateScreen();
        osMutexRelease(i2cMutexHandle);

        counter = (counter + 1) % 100;
        frames++;

        if ((osKernelSysTick() - t_sec) >= 1000) {
            t_sec += 1000;
            fps = frames;
            frames = 0;
        }
    }
}

void App_UartTask(void)
{
    char    line[CMD_LINE_MAX];
    uint8_t len = 0;

    for (;;) {
        osEvent evt = osMessageGet(uartRxQueueHandle, osWaitForever);
        if (evt.status != osEventMessage) continue;

        uint8_t b = (uint8_t)evt.value.v;

        if (b == '\n' || b == '\r') {
            if (len > 0) {
                line[len] = '\0';
                process_command(line);
                len = 0;
            }
        } else if (len < CMD_LINE_MAX - 1) {
            line[len++] = (char)b;
        } else {
            len = 0;
        }
    }
}
