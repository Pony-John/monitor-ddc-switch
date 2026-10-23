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
#define INPUT_DP  0x0F

int main(void) {
    int fd = open(I2C_BUS, O_RDWR);
    if (fd < 0) { perror("open"); return 1; }

    unsigned char req[7] = { 0x51, 0x84, 0x03, VCP_INPUT, 0x00, INPUT_DP, 0x00 };
    unsigned char c = 0x6E;
    for (int i = 0; i < 6; i++) c ^= req[i];
    req[6] = c;

    printf("发送 Set VCP 0x60 = 0x0F (DP): ");
    for (int i = 0; i < 7; i++) printf("%02X ", req[i]);
    printf("\n");

    struct i2c_msg msg = { .addr = DDC_ADDR, .flags = 0, .len = 7, .buf = req };
    struct i2c_rdwr_ioctl_data data = { .msgs = &msg, .nmsgs = 1 };
    if (ioctl(fd, I2C_RDWR, &data) < 0) {
        fprintf(stderr, "写失败: %s\n", strerror(errno));
    } else {
        printf("写事务返回成功，等待 200ms 观察显示器...\n");
    }
    usleep(200000);
    close(fd);
    return 0;
}
