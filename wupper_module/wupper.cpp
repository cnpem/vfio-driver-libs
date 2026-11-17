/*******************************************************************/
/*                                                                 */
/* This is the C++ source code of the WupperCard object               */
/*                                                                 */
/* Author: Markus Joos, CERN                                       */
/*                                                                 */
/**C 2019 Ecosoft - Made from at least 80% recycled source code*****/

/***************************************************************************
 * Copyright (C) 2001-2021 CERN for the benefit of the ATLAS collaboration.*
 * Licensed under the Apache License, version 2.0.                         *
 *                                                                         *
 * Contributors                                                            *
 * ============                                                            *
 * Andrea Borga <andrea.borga@cern.ch>                                     *
 * Carlo Alberto Gottardo <carlo.gottardo@cern.ch>                         *
 * Elena Zhivun <elena.zhivun@cern.ch>                                     *
 * Enrico Gamberini <enrico.gamberini@cern.ch>                             *
 * Frans Schreuder <fransschreuder@gmail.com>                              *
 * Gokhan UNEL <gokhan.unel@cern.ch>                                       *
 * Henk Boterenbrood <boterenbrood@nikhef.nl>                              *
 * Jorn Schumacher <jorn.schumacher@cern.ch>                               *
 * Mark Donszelmann <Mark.Donszelmann@cern.ch>                             *
 **************************************************************************/

/*******************************************************************
 *                                                                 *
 * The following source is derivative work, original copyright     *
 * and attribution notice above                                    *
 ******************************************************************/

#include "wupper.h"
#include <sys/mman.h>

// Constants
#define MAX_TLP_BYTES 256

Wupper::Wupper(const std::string device_name, int iommu_group_id)
    : bar0(DataBuffer())
    , bar1(DataBuffer())
    , interface(VFIO(device_name, iommu_group_id))
{
    interface.bar_map_buffer(VFIO_PCI_BAR0_REGION_INDEX, bar0);
    bar0_regs = (wuppercard_bar0_regs_t *)bar0.vaddr;

    interface.bar_map_buffer(VFIO_PCI_BAR1_REGION_INDEX, bar1);
    bar1_regs = (wuppercard_bar1_regs_t *)bar1.vaddr;

    interface.resize_efds(VFIO_PCI_MSIX_IRQ_INDEX);
}

void Wupper::dma_to_host(
    size_t transfer_size, unsigned long dst, int dma_index, bool wrap_around)
{
    // Verify parameters
    if (transfer_size <= 0)
        throw std::runtime_error(
            "Invalid parameter: Size less than or equal zero");

    if (dma_index < DMA_DESC_0 || dma_index > DMA_DESC_7)
        throw std::runtime_error(
            "Invalid parameter: DMA descriptor index out of range");

    // Create and enable DMA descriptor (Wupper)
    volatile dma_descriptor_t &dma_desc = bar0_regs->DMA_DESC[dma_index];

    // Higher half of the register
    dma_desc.start_address = dst;
    dma_desc.end_address = dst + transfer_size;

    // Lower half of the register
    dma_desc.tlp = MAX_TLP_BYTES / 4;
    dma_desc.read = 0;
    dma_desc.wrap_around = wrap_around;

    if (wrap_around) {
        dma_desc.read_ptr = dst;

        volatile dma_status_t &dma_status
            = bar0_regs->DMA_DESC_STATUS[dma_index];
        if (dma_status.even_addr_dma == dma_status.even_addr_pc) {
            // Make even_pc unequal to even_dma or endless dma won't start
            --dma_desc.read_ptr;
            ++dma_desc.read_ptr;
        }
    }

    // Address 0x0400 - DMA_DESC_ENABLE
    bar0_regs->DMA_DESC_ENABLE |= 0x1 << dma_index;
}

bool Wupper::dma_is_done(int dma_index)
{
    if (dma_index < DMA_DESC_0 || dma_index > DMA_DESC_7)
        throw std::runtime_error(
            "Invalid parameter: DMA descriptor index out of range");

    return (bool)!(bar0_regs->DMA_DESC_ENABLE & (0x1 << dma_index));
}

bool Wupper::dma_get_even_addr(int dma_index)
{
    if (dma_index < DMA_DESC_0 || dma_index > DMA_DESC_7)
        throw std::runtime_error(
            "Invalid parameter: DMA descriptor index out of range");

    return (bool)bar0_regs->DMA_DESC_STATUS[dma_index].even_addr_dma;
}

u_long Wupper::dma_get_current_addr(int dma_index)
{
    if (dma_index < DMA_DESC_0 || dma_index > DMA_DESC_7)
        throw std::runtime_error(
            "Invalid parameter: DMA descriptor index out of range");

    return bar0_regs->DMA_DESC_STATUS[dma_index].current_address;
}

void Wupper::dma_update_read_ptr(int dma_index)
{
    if (dma_index < DMA_DESC_0 || dma_index > DMA_DESC_7)
        throw std::runtime_error(
            "Invalid parameter: DMA descriptor index out of range");

    volatile dma_descriptor_t &dma_desc = bar0_regs->DMA_DESC[dma_index];

    dma_desc.read_ptr = dma_get_current_addr(dma_index);
}

void Wupper::read_region_info(int index)
{
    struct vfio_region_info region_info;
    interface.get_region_info(region_info, index);

    printf("Region %d info\nFlags: 0b%04b\nSize: %llu\nOffset: %llu\n\n",
        region_info.index, region_info.flags, region_info.size,
        region_info.offset);
}

void Wupper::read_device_info()
{
    struct vfio_device_info dev_info;
    interface.get_device_info(dev_info);

    printf("Device %s info\nFlags: 0b%09b\nRegions: %d\nIRQs: %d\n\n",
        interface.device_name.c_str(), dev_info.flags, dev_info.num_regions,
        dev_info.num_irqs);
}

void Wupper::enable_irq(int sub_index)
{
    if (sub_index < 0 || sub_index > 7)
        throw std::runtime_error(
            "Invalid parameter: IRQ sub_index out of range");

    bar1_regs->INT_TAB_ENABLE |= 1 << sub_index;

    interface.set_irq(VFIO::SET_EFD_IRQ, VFIO_PCI_MSIX_IRQ_INDEX, sub_index);
}

Wupper::~Wupper() { }
