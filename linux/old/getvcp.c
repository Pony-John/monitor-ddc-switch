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
        fprintf(stderr, "提示: 需要 root 权限或属于 i2c 组。\n");
        return 1;
    }

    /* 构造 Get VCP 0x60 请求: 0x51 0x82 0x01 0x60 checksum */
    unsigned char req[5];
    req[0] = 0x51;   /* 主机源地址 */
    req[1] = 0x82;   /* 长度 2 | 0x80 (操作码 + VCP码) */
    req[2] = 0x01;   /* 操作码: Get VCP Request */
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

    /* 等显示器准备应答 */
    usleep(100000);

    /* 读取应答，最多重试 3 次 */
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
        fprintf(stderr, "读取应答最终失败。\n");
        return 1;
    }

    hexdump("收到应答", resp, sizeof(resp));

    /* 解析: [0]=0x6E, [1]=长度|0x80, [2]=结果码, [3]=操作码, [4]=VCP码 */
    if (resp[0] != 0x6E) {
        fprintf(stderr, "应答头异常: 期望 0x6E, 实际 0x%02X\n", resp[0]);
        return 1;
    }
    unsigned char result = resp[2];
    unsigned char opcode = resp[3];
    unsigned char vcp    = resp[4];

    printf("\n==== 解析结果 ====\n");
    printf("结果码: 0x%02X ", result);
    switch (result) {
        case 0x00: printf("(成功)\n"); break;
        case 0x01: printf("(不支持该 VCP)\n"); break;
        case 0x02: printf("(参数无效)\n"); break;
        default:   printf("(其他错误/未知)\n"); break;
    }
    printf("操作码: 0x%02X (期望 0x01)\n", opcode);
    printf("VCP码 : 0x%02X (期望 0x%02X)\n", vcp, VCP_INPUT);

    if (result == 0x00 && opcode == 0x01 && vcp == VCP_INPUT) {
        /* [5]=类型, [6]=值高, [7]=值低, [8]=最大值高, [9]=最大值低 */
        unsigned char type    = resp[5];
        unsigned int  curval  = (resp[6] << 8) | resp[7];
        unsigned int  maxval  = (resp[8] << 8) | resp[9];

        printf("类型  : 0x%02X\n", type);
        printf("当前值: 0x%02X (%u)  ", curval, curval);
        switch (curval) {
            case 0x0F: printf("→ DP\n"); break;
            case 0x11: printf("→ HDMI\n"); break;
            default:   printf("→ 未知输入源\n"); break;
        }
        printf("最大值: 0x%02X (%u)\n", maxval, maxval);

        if (maxval == 0) {
            printf("\n注意: 最大值为 0，说明该 VCP 在显示器侧可能是只写/瞬时类型，\n");
            printf("      读回值不一定反映真实状态，但仍可证明读通道是通的。\n");
        }
        printf("\n✅ 读通道正常，可以进行 Set VCP 0x60 测试。\n");
    } else {
        printf("\n❌ 读请求未被正常接受，先不要急发 Set，需要先排查通道。\n");
    }

    return 0;
}
