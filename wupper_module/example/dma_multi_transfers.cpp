#include "../wupper.h"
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

        // Initialize interrupt to signal data transfer
        printf("IRQ ID: %d\n", IRQ_ID);
        xupp3r.enable_irq(IRQ_ID);

        // Setup for epoll
        struct epoll_event ev, ev_ret;
        int epollfd;

        epollfd = epoll_create1(EPOLL_CLOEXEC);
        if (epollfd == -1)
            throw std::runtime_error(
                "epoll_create1(): Error opening epoll instance");

        ev.data.fd = xupp3r.interface.efds[IRQ_ID];
        ev.events = EPOLLIN;
        if (epoll_ctl(
                epollfd, EPOLL_CTL_ADD, xupp3r.interface.efds[IRQ_ID], &ev)
            == -1)
            throw std::runtime_error(
                "epoll_ctl(): Error adding fd to interest list");

        // Test data transfer
        xupp3r.interface.dma_map_buffer(buf);
        xupp3r.dma_to_host(
            transfer_size, (unsigned long)buf.iova, DMA_DESC_0, true);

        int ret;
        eventfd_t efd;
        ret = epoll_wait(epollfd, &ev_ret, 1, 1000);
        if (ret < 0)
            throw std::runtime_error("select(): Error reading eventfd");
        else if (ret)
            if (read(xupp3r.interface.efds[IRQ_ID], &efd, sizeof(unsigned long))
                < 0)
                throw std::runtime_error("read(): Error reading eventfd;");
            else {
                printf(
                    "Interrupt correctly captured!\n efd counter: %lu\n", efd);
                printf("Returned event struct:\n data_fd: %d\n events: %04x\n",
                    ev_ret.data.fd, ev_ret.events);
            }
        else
            printf("Interrupt test timeout\n");

        printf("DMA current addr %lu\n", xupp3r.dma_get_current_addr(DMA_DESC_0));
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
