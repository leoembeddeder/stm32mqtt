/**
	************************************************************
	************************************************************
	************************************************************
	*	文件名： 	delay.c
	*
	*	作者： 		张继瑞
	*
	*	日期： 		2016-11-23
	*
	*	版本： 		V1.0
	*
	*	说明： 		利用systick做阻塞式延时
	*
	*	修改记录：	
	************************************************************
	************************************************************
	************************************************************
**/

//单片机头文件
#include "stm32f10x.h"

//delay头文件
#include "delay.h"


//延时系数
unsigned char UsCount = 0;
unsigned short MsCount = 0;


/*
************************************************************
*	函数名称：	Delay_Init
*
*	函数功能：	systick初始化
*
*	入口参数：	无
*
*	返回参数：	无
*
*	说明：		
************************************************************
*/
void Delay_Init(void)
{

	SysTick->CTRL &= ~(1 << 2);  // ?? AHB/8
	SysTick->LOAD = (72000000 / 8 / 1000) - 1; // 1ms
	SysTick->VAL = 0;
	SysTick->CTRL |= (1 << 1) | (1 << 0); // ???? + ?? SysTick
	
}

/*
************************************************************
*	函数名称：	DelayUs
*
*	函数功能：	微秒级延时
*
*	入口参数：	us：延时的时长
*
*	返回参数：	无
*
*	说明：		此时钟(21MHz)最大延时798915us
************************************************************
*/
void DelayUs(unsigned short us)
{

	 uint32_t ticks = us * (72000000 / 8 / 1000000); // 9 ticks/us at 72MHz
    uint32_t start = SysTick->VAL;
    uint32_t now;

    while (1)
    {
        now = SysTick->VAL;

        // ???????(SysTick ?????,????)
        if (start >= now)
        {
            if ((start - now) >= ticks)
                break;
        }
        else  // ?????,? LOAD ????
        {
            if ((start + (SysTick->LOAD - now)) >= ticks)
                break;
        }
    }
}

volatile uint32_t ms_count = 0;

void SysTick_Handler(void)
{
    ms_count++; // ? 1ms ??
}

void DelayXms(uint32_t ms)
{
    uint32_t start = ms_count;
    while ((ms_count - start) < ms);
}
void DelayMs(uint32_t ms)
{
    uint32_t start = ms_count;
    while ((ms_count - start) < ms);
}
