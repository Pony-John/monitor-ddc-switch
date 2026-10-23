#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <sys/ioctl.h>
#include <linux/i2c-dev.h>
#include <linux/i2c.h>

int main(int argc, char *argv[]) {
    if (argc < 5) {
        fprintf(stderr, "用法: %s <bus> <slave_hex> <byte_hex> [<byte_hex> ...]\n", argv[0]);
        return 1;
    }
    int bus = atoi(argv[1]);
    int addr = (int)strtol(argv[2], NULL, 16);
    unsigned char buf[32];
    int n = 0;
    for (int i = 3; i < argc && n < 32; i++)
        buf[n++] = (unsigned char)strtol(argv[i], NULL, 16);

    char path[32];
    snprintf(path, sizeof(path), "/dev/i2c-%d", bus);
    int fd = open(path, O_RDWR);
    if (fd < 0) { fprintf(stderr, "打开失败: %s\n", strerror(errno)); return 2; }
    if (ioctl(fd, I2C_SLAVE, addr) < 0) {
        fprintf(stderr, "设置从机地址失败: %s\n", strerror(errno)); close(fd); return 3;
    }
    struct i2c_rdwr_ioctl_data msgset;
    struct i2c_msg msg;
    msg.addr = addr; msg.flags = 0; msg.len = n; msg.buf = buf;
    msgset.msgs = &msg; msgset.nmsgs = 1;

    int ret = ioctl(fd, I2C_RDWR, &msgset);
    close(fd);
    if (ret < 0) { fprintf(stderr, "I2C 传输失败: %s\n", strerror(errno)); return 4; }
    return 0;
}
