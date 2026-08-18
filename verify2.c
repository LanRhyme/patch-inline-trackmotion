#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdint.h>

int main(int argc, char *argv[]) {
    if (argc < 3) return 1;
    int fd = open(argv[1], O_RDONLY);
    if (fd < 0) { perror("open"); return 1; }
    unsigned long addr = strtoul(argv[2], NULL, 16);
    uint32_t buf[4];
    lseek(fd, addr, SEEK_SET);
    read(fd, buf, 16);
    printf("0x%lx: %08x %08x %08x %08x\n", addr, buf[0], buf[1], buf[2], buf[3]);
    close(fd);
    return 0;
}
