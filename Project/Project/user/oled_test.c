/* SSD1306 兼容的 128x64 OLED 驱动（软件 IIC：SCL = P1.5，SDA = P1.4）
 *
 * 抗干扰与恢复：
 *   1) 总线放慢：每次电平变化后留 OLED_IIC_DELAY_US；
 *   2) 每条 IIC 事务看 ACK，失败整条重发（最多 OLED_RETRY 次）；
 *   3) 先清显存、最后才发 0xAF 开显示；
 *   4) 开漏前先开内部上拉（逐飞 GPO_OPEN_DRAIN 不置 PxPU）；
 *   5) 运行中恢复用短 settle，避免主循环被 100ms 堵住像死机。
 *
 * 控制器参考：https://cdn-shop.adafruit.com/datasheets/SSD1306.pdf
 */
#include "zf_common_headfile.h"
#include "oled_test.h"

#define OLED_IIC_DELAY_US   8       /* 软件 IIC 半周期，8us 约 60kHz */
#define OLED_RETRY          3       /* 单条事务最多重发次数 */
#define OLED_SETTLE_COLD_MS 20u     /* 上电初始化等待 */
#define OLED_SETTLE_FAST_MS 5u      /* 运行中恢复等待 */

static uint8 test_oled_addr;        /* 实际应答的 7 位地址：0x3C 或 0x3D */
static uint8 test_oled_ok;          /* 1 = 屏在线且已初始化，0 = 掉线 */

/* 128 个 0，清屏时整页一次发完 */
static uint8 oled_zero_buf[128];

static const uint8 oled_cmd_af[1] = {0xAF};

/* 初始化命令表：故意不放 0xAF，等显存清干净再开显示 */
static const uint8 oled_init_cmds[] =
{
    0xAE,               /* 关显示 */
    0xD5, 0x80,         /* 时钟分频 */
    0xA8, 0x3F,         /* 多路复用 = 64 行 */
    0xD3, 0x00,         /* 显示偏移 = 0 */
    0x40,               /* 起始行 = 0 */
    0x8D, 0x14,         /* 开电荷泵 */
    0x20, 0x02,         /* 页寻址模式 */
    0xA1,               /* 段重映射（左右方向） */
    0xC8,               /* COM 扫描方向（上下方向） */
    0xDA, 0x12,         /* COM 引脚配置 */
    0x81, 0x7F,         /* 对比度 */
    0xD9, 0xF1,         /* 预充电周期 */
    0xDB, 0x40,         /* VCOMH */
    0xA4,               /* 显示跟随显存 */
    0xA6,               /* 正常显示（非反色） */
    0x2E                /* 关滚动 */
};

/*-------------------------------------------------------------------------------------------------------------------
* 函数简介     软件 IIC 基础时序
*------------------------------------------------------------------------------------------------------------------*/
static void test_iic_delay(void)
{
    system_delay_us(OLED_IIC_DELAY_US);
}

/* 先开内部上拉，再切开漏：GPO_OPEN_DRAIN 只改模式位，不置 PxPU */
static void oled_bus_gpio_init(void)
{
    gpio_init(IO_P14, GPI, 1, GPI_PULL_UP);     /* SDA */
    gpio_init(IO_P15, GPI, 1, GPI_PULL_UP);     /* SCL */
    gpio_init(IO_P14, GPO, 1, GPO_OPEN_DRAIN);
    gpio_init(IO_P15, GPO, 1, GPO_OPEN_DRAIN);
}

/* 释放 SCL 并等它真的变高 */
static uint8 test_iic_high(void)
{
    uint8 timeout;

    gpio_high(IO_P15);
    for(timeout = 0; timeout < 100; timeout++)
    {
        if(gpio_get_level(IO_P15))
        {
            test_iic_delay();
            return 1;
        }
        system_delay_us(1);
    }
    return 0;
}

static void test_iic_stop(void)
{
    gpio_low(IO_P15);
    gpio_low(IO_P14);
    test_iic_delay();
    test_iic_high();
    gpio_high(IO_P14);                  /* SCL 高时 SDA 由低变高 = 停止位 */
    test_iic_delay();
}

static uint8 test_iic_start(void)
{
    gpio_high(IO_P14);                  /* 先释放 SDA */
    if(!test_iic_high())                { return 0; }
    if(!gpio_get_level(IO_P14))         { return 0; }
    gpio_low(IO_P14);                   /* SCL 高时 SDA 由高变低 = 起始位 */
    test_iic_delay();
    gpio_low(IO_P15);
    return 1;
}

/* 发一个字节，返回 1 = 从机应答，0 = 没应答（或 SCL 拉不高） */
static uint8 test_iic_byte(uint8 value)
{
    uint8 i, ack;

    for(i = 0; i < 8; i++)
    {
        gpio_set_level(IO_P14, (value & 0x80) != 0);
        test_iic_delay();
        if(!test_iic_high())
        {
            gpio_low(IO_P15);
            return 0;
        }
        gpio_low(IO_P15);
        value <<= 1;
    }

    gpio_high(IO_P14);                  /* 释放 SDA，读应答 */
    test_iic_delay();
    if(!test_iic_high())
    {
        gpio_low(IO_P15);
        return 0;
    }
    ack = !gpio_get_level(IO_P14);
    gpio_low(IO_P15);
    return ack;
}

/*-------------------------------------------------------------------------------------------------------------------
* 函数简介     一次完整的 IIC 写事务
*------------------------------------------------------------------------------------------------------------------*/
static uint8 test_oled_write(uint8 control, const uint8 *buf, uint8 len)
{
    uint8 i, ok;

    ok = test_iic_start();
    if(ok) { ok = test_iic_byte((uint8)(test_oled_addr << 1)); }
    if(ok) { ok = test_iic_byte(control); }
    for(i = 0; (0 != ok) && (i < len); i++)
    {
        ok = test_iic_byte(buf[i]);
    }
    test_iic_stop();
    return ok;
}

static uint8 test_oled_write_retry(uint8 control, const uint8 *buf, uint8 len)
{
    uint8 n;

    for(n = 0; n < OLED_RETRY; n++)
    {
        if(test_oled_write(control, buf, len)) { return 1; }
        system_delay_us(50);
    }
    return 0;
}

static uint8 test_oled_probe(uint8 address)
{
    uint8 ok;

    ok = test_iic_start();
    if(ok) { ok = test_iic_byte((uint8)(address << 1)); }
    test_iic_stop();
    return ok;
}

/*-------------------------------------------------------------------------------------------------------------------
* 函数简介     把 8 页显存全部写 0
*------------------------------------------------------------------------------------------------------------------*/
static uint8 oled_clear_ram(void)
{
    uint8 page;
    uint8 pos[3];

    for(page = 0; page < 8; page++)
    {
        pos[0] = (uint8)(0xB0 | page);
        pos[1] = 0x00;
        pos[2] = 0x10;
        if(!test_oled_write_retry(0x00, pos, 3)) { return 0; }
        if(!test_oled_write_retry(0x40, oled_zero_buf, 128)) { return 0; }
    }
    return 1;
}

/*-------------------------------------------------------------------------------------------------------------------
* 函数简介     初始化核心：settle_ms 区分上电与运行中恢复
*------------------------------------------------------------------------------------------------------------------*/
static void oled_init_core(uint16 settle_ms)
{
    uint8 try, ok;
    uint16 i;

    test_oled_ok = 0;
    oled_bus_gpio_init();
    if(settle_ms > 0)
    {
        system_delay_ms(settle_ms);
    }

    for(i = 0; i < 128; i++)
    {
        oled_zero_buf[i] = 0;
    }

    if(test_oled_probe(0x3C))       { test_oled_addr = 0x3C; }
    else if(test_oled_probe(0x3D))  { test_oled_addr = 0x3D; }
    else
    {
        printf("OLED: no ACK at 3C/3D\r\n");
        return;
    }

    ok = 0;
    for(try = 0; try < OLED_RETRY; try++)
    {
        ok = test_oled_write_retry(0x00, oled_init_cmds, (uint8)sizeof(oled_init_cmds));
        ok &= oled_clear_ram();
        if(ok) { break; }
        system_delay_ms(5);
    }

    if(!ok)
    {
        printf("OLED addr=%02X init fail\r\n", (uint16)test_oled_addr);
        return;
    }

    test_oled_ok = 1;
    if(!test_oled_write_retry(0x00, oled_cmd_af, 1))
    {
        test_oled_ok = 0;
        printf("OLED addr=%02X display-on fail\r\n", (uint16)test_oled_addr);
        return;
    }
    printf("OLED addr=%02X ok\r\n", (uint16)test_oled_addr);
}

void OLED_Init(void)
{
    oled_init_core(OLED_SETTLE_COLD_MS);
}

void OLED_RecoverInit(void)
{
    oled_init_core(OLED_SETTLE_FAST_MS);
}

uint8 OLED_IsReady(void)
{
    return test_oled_ok;
}

/* 补发 0xAF：被复位成关显示时仍可能 ACK，需靠这条命令拉回 */
uint8 OLED_DisplayOn(void)
{
    if(!test_oled_ok) { return 0; }
    if(!test_oled_write_retry(0x00, oled_cmd_af, 1))
    {
        test_oled_ok = 0;
        return 0;
    }
    return 1;
}

static uint8 OLED_SetPosition(uint8 column, uint8 page)
{
    uint8 pos[3];

    pos[0] = (uint8)(0xB0 | page);
    pos[1] = (uint8)(column & 0x0F);
    pos[2] = (uint8)(0x10 | (column >> 4));
    return test_oled_write_retry(0x00, pos, 3);
}

void OLED_Clear(void)
{
    if(!test_oled_ok) { return; }
    if(!oled_clear_ram()) { test_oled_ok = 0; }
}

void OLED_ShowChar(uint8 column, uint8 row, uint8 character)
{
    uint8 half, x, y, value, col_buf[8];

    if(!test_oled_ok || column > 15 || row > 6) { return; }
    if(character < 32 || character > 126) { character = 32; }

    for(half = 0; half < 2; half++)
    {
        if(!OLED_SetPosition((uint8)(column * 8), (uint8)(row + half)))
        {
            test_oled_ok = 0;
            return;
        }

        for(x = 0; x < 8; x++)
        {
            value = 0;
            for(y = 0; y < 8; y++)
            {
                if(ascii_font_8x16[character - 32][half * 8 + y] & (0x01 << x))
                {
                    value |= (uint8)(1 << y);
                }
            }
            col_buf[x] = value;
        }

        if(!test_oled_write_retry(0x40, col_buf, 8))
        {
            test_oled_ok = 0;
            return;
        }
    }
}

void OLED_ShowString(uint8 column, uint8 row, char *text)
{
    while(*text && column < 16)
    {
        if(!test_oled_ok) { return; }
        OLED_ShowChar(column, row, (uint8)(*text));
        column++;
        text++;
    }
}

void OLED_ShowNumber(uint8 column, uint8 row, uint16 number)
{
    number %= 10000;
    OLED_ShowChar(column,     row, (uint8)('0' + number / 1000));
    OLED_ShowChar((uint8)(column + 1), row, (uint8)('0' + number / 100 % 10));
    OLED_ShowChar((uint8)(column + 2), row, (uint8)('0' + number / 10 % 10));
    OLED_ShowChar((uint8)(column + 3), row, (uint8)('0' + number % 10));
}
