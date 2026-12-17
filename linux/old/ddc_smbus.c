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
    if (argc != 6) {
        fprintf(stderr, "用法: %s <bus> <slave_hex> <source_hex> <vcp_hex> <value_hex>\n", argv[0]);
        return 1;
    }
    int bus = atoi(argv[1]);
    int addr = (int)strtol(argv[2], NULL, 16);
    unsigned char src = (unsigned char)strtol(argv[3], NULL, 16);
    unsigned char vcp = (unsigned char)strtol(argv[4], NULL, 16);
    unsigned short val = (unsigned short)strtol(argv[5], NULL, 16);

    unsigned char vh = (val >> 8) & 0xFF;
    unsigned char vl = val & 0xFF;
    unsigned char cs = src ^ 0x84 ^ 0x03 ^ vcp ^ vh ^ vl;
    unsigned char payload[6] = { 0x84, 0x03, vcp, vh, vl, cs };

    char path[32];
    snprintf(path, sizeof(path), "/dev/i2c-%d", bus);
    int fd = open(path, O_RDWR);
    if (fd < 0) { fprintf(stderr, "打开失败: %s\n", strerror(errno)); return 2; }
    if (ioctl(fd, I2C_SLAVE, addr) < 0) {
        fprintf(stderr, "设置从机地址失败: %s\n", strerror(errno)); close(fd); return 3;
    }

    struct i2c_smbus_ioctl_data args;
    union i2c_smbus_data data;
    data.block[0] = sizeof(payload);
    memcpy(&data.block[1], payload, sizeof(payload));

    args.read_write = I2C_SMBUS_WRITE;
    args.command = src;
    args.size = I2C_SMBUS_I2C_BLOCK_DATA;
    args.data = &data;

    int ret = ioctl(fd, I2C_SMBUS, &args);
    close(fd);
    if (ret < 0) { fprintf(stderr, "SMBus 传输失败: %s\n", strerror(errno)); return 4; }
    return 0;
}
