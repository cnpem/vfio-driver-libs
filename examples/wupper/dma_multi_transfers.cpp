#include "../../modules/wupper/wupper.h"
#include <csignal>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <sys/mman.h>

#define MAX_TRANSFER 2084065280UL
#define REGION_SIZE 4096
#define IRQ_ID 0
int32_t read_region(void *region, uint64_t offset, uint64_t length);
void sig_int_handler(int);

int main(int argc, char **argv)
{
    try {
        // Verify command line arguments
        if (argc != 3)
            throw std::runtime_error(
                "Command usage <Device DBDF> <IOMMU group ID>");

        int sa_stat;
        static struct sigaction sa;

        sigemptyset(&sa.sa_mask);
        sa.sa_flags = 0;
        sa.sa_handler = sig_int_handler;
        if (sigaction(SIGINT, &sa, NULL) < 0)
            throw std::runtime_error("Failed to install signal handler");

        // Initialize device interface
        Wupper xupp3r = Wupper(argv[1], std::stoi(argv[2]));

        // Initialize regions to receive data
        size_t transfer_size = REGION_SIZE;
        DataBuffer buf;
        buf.realloc_buffer(transfer_size, PROT_READ | PROT_WRITE);
        buf.iova = 0x1000;

        // Start data transfer
        xupp3r.interface.dma_map_buffer(buf);
        xupp3r.dma_to_host(
            transfer_size, (unsigned long)buf.iova, DMA_DESC_0, true);

        while (true) {
            xupp3r.dma_update_read_ptr(DMA_DESC_0);
            printf("DMA current addr: %lu\n", xupp3r.dma_get_current_addr(DMA_DESC_0));
        }
    } catch (std::runtime_error &e) {
        std::perror(e.what());
        exit(1);
    }

    return 0;
}

int32_t read_region(void *region, uint64_t offset, uint64_t length)
{
    volatile uint8_t *ptr = (uint8_t *)((uintptr_t)region + offset);
    printf("0x%04x # ", (unsigned int)offset);
    for (int i = 1; i <= length; i++) {
        printf("%02x ", ptr[i - 1]);
        if (i % 16 == 0)
            printf("\n0x%04x # ", i);
    }
    printf("\n");

    return 0;
}

void sig_int_handler(int)
{
    exit(1);
}
