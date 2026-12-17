#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <sys/ioctl.h>
#include <linux/i2c-dev.h>
#include <linux/i2c.h>

#define I2C_BUS "/dev/i2c-5"
#define DISPLAY_ADDR 0x37
#define MAX_RETRIES 3

// 读取 VCP 值
int ddc_get_vcp(int fd, unsigned char vcp_code, unsigned char *out_val) {
    struct i2c_rdwr_ioctl_data msgset;
    struct i2c_msg msgs[2];
    unsigned char wbuf[5];
    unsigned char rbuf[12];
    int i, ret;

    wbuf[0] = 0x51; wbuf[1] = 0x82; wbuf[2] = 0x01;
    wbuf[3] = vcp_code;
    wbuf[4] = wbuf[0] ^ wbuf[1] ^ wbuf[2] ^ wbuf[3];

    msgs[0].addr = DISPLAY_ADDR; msgs[0].flags = 0;
    msgs[0].len = 5; msgs[0].buf = wbuf;
    msgs[1].addr = DISPLAY_ADDR; msgs[1].flags = I2C_M_RD;
    msgs[1].len = 12; msgs[1].buf = rbuf;

    msgset.msgs = msgs; msgset.nmsgs = 2;

    for (i = 0; i < MAX_RETRIES; i++) {
        memset(rbuf, 0, sizeof(rbuf));
        // 发送一个0x00字节重置显示器状态
        unsigned char zero = 0x00;
        if (write(fd, &zero, 1) != 1) continue;
        usleep(50000);
        ret = ioctl(fd, I2C_RDWR, &msgset);
        if (ret >= 0 && (rbuf[2] & 0x80)) {
            *out_val = (rbuf[9] << 8) | rbuf[10];
            return 0;
        }
        usleep(100000);
    }
    return -1;
}

// 设置 VCP 值
int ddc_set_vcp(int fd, unsigned char vcp_code, unsigned short value) {
    struct i2c_rdwr_ioctl_data msgset;
    struct i2c_msg msg;
    unsigned char buf[7];
    int i, ret;

    buf[0] = 0x51; // 先试标准地址，如果不行再试0x50
    buf[1] = 0x84; buf[2] = 0x03; buf[3] = vcp_code;
    buf[4] = (value >> 8) & 0xFF; buf[5] = value & 0xFF;
    buf[6] = buf[0] ^ buf[1] ^ buf[2] ^ buf[3] ^ buf[4] ^ buf[5];

    msg.addr = DISPLAY_ADDR; msg.flags = 0;
    msg.len = 7; msg.buf = buf;
    msgset.msgs = &msg; msgset.nmsgs = 1;

    for (i = 0; i < MAX_RETRIES; i++) {
        ret = ioctl(fd, I2C_RDWR, &msgset);
        if (ret >= 0) return 0;
        usleep(100000);
    }
    return -1;
}

int main(int argc, char *argv[]) {
    int fd;
    unsigned short target_val;
    unsigned char current_val = 0;

    if (argc > 1) {
        target_val = (unsigned short)strtol(argv[1], NULL, 16);
    } else {
        target_val = 0x11; // 默认 HDMI-1
    }

    printf("目标 VCP 0x60 = 0x%04X\n", target_val);

    fd = open(I2C_BUS, O_RDWR);
    if (fd < 0) { perror("open"); return 1; }
    if (ioctl(fd, I2C_SLAVE, DISPLAY_ADDR) < 0) { perror("ioctl"); close(fd); return 1; }

    // 1. 先读取当前值
    printf("1. 读取当前输入源...\n");
    if (ddc_get_vcp(fd, 0x60, &current_val) == 0) {
        printf("   当前值: 0x%04X\n", current_val);
    } else {
        printf("   读取失败 (这可能是正常的，某些显示器不响应)\n");
    }

    // 2. 设置新值
    printf("2. 设置新输入源...\n");
    if (ddc_set_vcp(fd, 0x60, target_val) == 0) {
        printf("   设置命令已发送\n");
    } else {
        printf("   设置失败\n");
        close(fd); return 1;
    }

    // 3. 等待并再次读取验证
    printf("3. 等待 500ms 后验证...\n");
    usleep(500000);
    if (ddc_get_vcp(fd, 0x60, &current_val) == 0) {
        printf("   验证读取值: 0x%04X\n", current_val);
        if (current_val == target_val) {
            printf("   ✅ 切换成功!\n");
        } else {
            printf("   ❌ 值未改变，切换可能失败\n");
        }
    } else {
        printf("   验证读取失败\n");
    }

    close(fd);
    return 0;
}
