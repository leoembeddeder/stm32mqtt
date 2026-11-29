//单片机头文件
#include "stm32f10x.h"

//网络协议层
#include "onenet.h"

//网络设备
#include "esp8266.h"

//硬件驱动
#include "delay.h"
#include "usart.h"
#include "led.h"
#include "key.h"
#include "dht11.h"
#include "oled.h"

//C库
#include <string.h>
#include<stdio.h>
#define ESP8266_ONENET_INFO		"AT+CIPSTART=\"TCP\",\"mqtts.heclouds.com\",1883\r\n"
#define ESP8266_WIFI_INFO		"AT+CWJAP=\"ChinaNet-Rqtw\",\"hp4qbyq7\"\r\n"
#ifdef __GNUC__
/* With GCC/RAISONANCE, small printf (option LD Linker->Libraries->Small printf
   set to 'Yes') calls __io_putchar() */
#define PUTCHAR_PROTOTYPE int __io_putchar(int ch)
#else
#define PUTCHAR_PROTOTYPE int fputc(int ch, FILE *f)
#endif /* __GNUC__ */

void Hardware_Init(void);

void Display_Init(void);

void Refresh_Data(void);

u8 temp, humi;


// 毫秒计时器（需在定时器中每毫秒自增）
volatile extern uint32_t ms_count;

// 用户任务定时器
uint32_t t1s = 1;
uint32_t t5s = 0;
uint32_t t10s = 0;
uint32_t t50ms = 0;
/*
************************************************************
*	函数名称：	main
*
*	函数功能：
*
*	入口参数：	无
*
*	返回参数：	0
*
*	说明：
************************************************************
*/
#define ApplicationAddress    0x08000000

typedef void (*pFunction)(void);

pFunction Jump_To_Application;
uint32_t JumpAddress;

void GPIO_ToggleBits(GPIO_TypeDef *GPIOx, uint16_t GPIO_Pin) {
    GPIOx->ODR ^= GPIO_Pin; // 直接对输出寄存器执行异或操作
}

int main(void) {
    unsigned short timeCount = 0; //发送间隔变量

    unsigned char *dataPtr = NULL;

    Hardware_Init(); //初始化外围硬件
    ESP8266_Init(); //初始化ESP8266

    //	UsartPrintf(USART_DEBUG, "Connect MQTTs Server...\r\n");
    OLED_Clear();
    OLED_ShowString(0, 0, "Connect MQTTs Server...", 16);
    while (ESP8266_SendCmd(ESP8266_ONENET_INFO, "CONNECT"))
        DelayXms(500);
    //	UsartPrintf(USART_DEBUG, "Connect MQTT Server Success\r\n");
    OLED_ShowString(0, 4, "Connect MQTT Server Success", 16);
    DelayXms(500);

    OLED_Clear();
    OLED_ShowString(0, 0, "Device login ...", 16);
    while (OneNet_DevLink()) //接入OneNET
    {
        ESP8266_SendCmd(ESP8266_ONENET_INFO, "CONNECT");
        DelayXms(500);
    }

    OneNET_Subscribe();

    Display_Init();
    while (1) {
        uint32_t now = ms_count;
        dataPtr = ESP8266_GetIPD(0);
        if (dataPtr != NULL) {
            OneNet_RevPro(dataPtr);
            Refresh_Data();
        }
        // 每 1 秒执行一次
        if (now - t1s >= 1000) {
            t1s = now;
        }

        // 每 5 秒执行一次
        if (now - t5s >= 5000) {
            printf("Check Onenet connect per 10111111111111111111s\r\n");
            t5s = now;
            DHT11_Read_Data(&temp, &humi);
            UsartPrintf(USART_DEBUG, "Send sensor data %d ℃, %d %RH, led is: %s\r\n", temp , humi, led_info.Led_Status ? "on" : "off");
            OneNet_SendData(); //发送数据
            //ESP8266_Clear();
        }

        // 每 10 秒执行一次
        if (now - t10s >= 10000) {
            t10s = now;
            printf("Check Onenet connect per 10s\r\n");
            if (!ESP8266_SendCmd("AT+CWJAP?\r\n", "WIFI DISCONNECT")) {
                while (ESP8266_SendCmd(ESP8266_WIFI_INFO, "GOT IP"))
                    DelayXms(500);
            }
            //是 TCP 连接已关闭
            if (!ESP8266_SendCmd("AT+CIPSTATUS\r\n", "STATUS:4")) {
               //接入OneNET
               do {
                    ESP8266_SendCmd(ESP8266_ONENET_INFO, "CONNECT");
                    DelayXms(500);
                } while (OneNet_DevLink());
            }
            // if (ESP8266_SendCmd("AT+CIPSTATUS\r\n", "STATUS:3")) {
            //     JumpAddress = *(__IO uint32_t*) (ApplicationAddress + 4);
            //     Jump_To_Application = (pFunction) JumpAddress;
            //     __set_MSP(*(__IO uint32_t*) ApplicationAddress);
            //     Jump_To_Application();
            // }
        }
    }
}

/*
************************************************************
*	函数名称：	Hardware_Init
*
*	函数功能：	硬件初始化
*
*	入口参数：	无
*
*	返回参数：	无
*
*	说明：		初始化单片机功能以及外接设备
************************************************************
*/
void Hardware_Init(void) {
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2); //中断控制器分组设置

    Delay_Init(); //systick初始化

    Usart1_Init(115200); //串口1，打印信息用

    Usart2_Init(115200); //串口2，驱动ESP8266用

    Key_Init();

    Led_Init(); //蜂鸣器初始化

    OLED_Init(); //初始化OLED

    while (DHT11_Init()) {
        //		UsartPrintf(USART_DEBUG, "DHT11 Error \r\n");
        OLED_ShowString(0, 0, "DHT11 Error", 16);
        DelayMs(1000);
    }

    //	UsartPrintf(USART_DEBUG, " Hardware init OK\r\n");
    OLED_Clear();
    OLED_ShowString(0, 0, "Hardware init OK", 16);
    DelayMs(1000);
}

void Display_Init(void) {
    OLED_Clear();

    OLED_ShowCHinese(0, 0, 1); //温
    OLED_ShowCHinese(18, 0, 2); //度
    OLED_ShowCHinese(36, 0, 0); //：
    OLED_ShowCHinese(72, 0, 3); //℃

    OLED_ShowCHinese(0, 3, 4); //湿
    OLED_ShowCHinese(18, 3, 5); //度
    OLED_ShowCHinese(36, 3, 0); //：
    OLED_ShowString(72, 3, "%", 16); //%

    OLED_ShowCHinese(0, 6, 6); //台
    OLED_ShowCHinese(18, 6, 7); //灯
    OLED_ShowCHinese(36, 6, 0); //：
}

void Refresh_Data(void) {
    char buf[3];
    sprintf(buf, "%2d", temp);
    OLED_ShowString(54, 0, buf, 16); //温度值

    sprintf(buf, "%2d", humi);
    OLED_ShowString(54, 3, buf, 16); //湿度值

    if (led_info.Led_Status) OLED_ShowCHinese(54, 6, 8); //亮
    else OLED_ShowCHinese(54, 6, 9); //灭
}


/**
  * @brief  Retargets the C library printf function to the USART.
  * @param  None
  * @retval None
  */


void _sys_exit(int x)
{
    x = x;
}

int __io_putchar(int ch, FILE *f) {
    while ((USART1->SR & 0X40) == 0); //循环发送,直到发送完毕

    USART1->DR = (u8) ch;
    return ch;
}
