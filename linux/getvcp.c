#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/ioctl.h>
#include <linux/i2c.h>
#include <linux/i2c-dev.h>

#define I2C_BUS   "/dev/i2c-5"
#define DDC_ADDR  0x37
#define VCP_INPUT 0x60

static void hexdump(const char *tag, const unsigned char *buf, int len) {
    printf("%s (%d字节): ", tag, len);
    for (int i = 0; i < len; i++) printf("%02X ", buf[i]);
    printf("\n");
}

static unsigned char xor_sum(unsigned char seed, const unsigned char *buf, int len) {
    unsigned char c = seed;
    for (int i = 0; i < len; i++) c ^= buf[i];
    return c;
}

int main(void) {
    int fd = open(I2C_BUS, O_RDWR);
    if (fd < 0) {
        fprintf(stderr, "打开 %s 失败: %s\n", I2C_BUS, strerror(errno));
        return 1;
    }

    /* 构造 Get VCP 0x60 请求: 0x51 0x82 0x01 0x60 checksum */
    unsigned char req[5];
    req[0] = 0x51;
    req[1] = 0x82;
    req[2] = 0x01;
    req[3] = VCP_INPUT;
    req[4] = xor_sum(0x6E, req, 4);

    hexdump("发送请求", req, 5);

    struct i2c_msg wmsg = { .addr = DDC_ADDR, .flags = 0, .len = 5, .buf = req };
    struct i2c_rdwr_ioctl_data wdata = { .msgs = &wmsg, .nmsgs = 1 };
    if (ioctl(fd, I2C_RDWR, &wdata) < 0) {
        fprintf(stderr, "写请求失败: %s\n", strerror(errno));
        close(fd);
        return 1;
    }

    usleep(100000);

    unsigned char resp[16];
    int ret = -1;
    for (int attempt = 1; attempt <= 5; attempt++) {
        memset(resp, 0, sizeof(resp));
        struct i2c_msg rmsg = {
            .addr = DDC_ADDR, .flags = I2C_M_RD,
            .len = sizeof(resp), .buf = resp
        };
        struct i2c_rdwr_ioctl_data rdata = { .msgs = &rmsg, .nmsgs = 1 };
        ret = ioctl(fd, I2C_RDWR, &rdata);
        if (ret >= 0) break;
        fprintf(stderr, "第 %d 次读失败: %s，100ms 后重试\n", attempt, strerror(errno));
        usleep(100000);
    }
    close(fd);
    if (ret < 0) {
        fprintf(stderr, "读取应答失败。\n");
        return 1;
    }

    hexdump("收到应答", resp, sizeof(resp));

    /* 应答格式:
     * [0] 源地址 0x6E
     * [1] 长度
     * [2] 操作码 (0x02 = VCP Feature Reply)
     * [3] 结果码 (0x00 = 无错误)
     * [4] VCP 码
     * [5] 类型
     * [6..7] 最大值 (高/低)
     * [8..9] 当前值 (高/低)
     * [10] 校验和
     */
    unsigned char opcode = resp[2];
    unsigned char result = resp[3];
    unsigned char vcp    = resp[4];
    unsigned char type   = resp[5];
    unsigned int  maxval = (resp[6] << 8) | resp[7];
    unsigned int  curval = (resp[8] << 8) | resp[9];

    printf("\n==== 解析结果 ====\n");
    printf("源地址: 0x%02X\n", resp[0]);
    printf("长度  : 0x%02X\n", resp[1]);
    printf("操作码: 0x%02X (VCP Feature Reply)\n", opcode);
    printf("结果码: 0x%02X\n", result);
    printf("VCP码 : 0x%02X\n", vcp);
    printf("类型  : 0x%02X\n", type);
    printf("最大值: 0x%04X (%u)\n", maxval, maxval);
    printf("当前值: 0x%04X (%u)  ", curval, curval);
    switch (curval) {
        case 0x0F: printf("-> DP\n"); break;
        case 0x11: printf("-> HDMI\n"); break;
        default:   printf("-> 未知\n"); break;
    }

    return 0;
}
