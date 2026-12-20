// The following functions run on the LCD owner outside IRQ context. Wait
// for the frame IRQ to finish, then check the DMA position with IRQs masked.
// A stale IRQ, active line or an imminent frame reload is not a safe window.
static bool flash_blank(uint *irq){
    uint32_t start=time_us_32(), frame=frame_count;
    while(time_us_32()-start<60000u){
        if(frame==frame_count){tight_loop_contents();continue;}
        *irq=save_and_disable_interrupts();
        frame=frame_count;
        uintptr_t addr=dma_hw->ch[timing_dma].read_addr;
        unsigned line=(addr-(uintptr_t)timing_table)/16;
        if(line>=TIMING_V_DISPLAY && line<TIMING_V_FRONT-4 &&
           !dma_channel_is_busy(lcd_dma) &&
           dma_hw->ch[lcd_dma2].read_addr==(uintptr_t)&row_table[BOARD_DISPLAY_HEIGHT+1] &&
           pio_sm_is_tx_fifo_empty(lcd_pio,parallel_sm))return true;
        restore_interrupts(*irq);
    }
    return false;
}

bool board_display_flash_begin(unsigned *irq){
    if(!display_initialized || !rgbe_ok || !nula_rgb565 || nula_reader!=arc_scan ||
       get_core_num()!=display_owner_core || __get_current_exception())return false;
    return flash_blank(irq);
}

// During the erase neither interrupts nor XIP (including PSRAM) are available.
// Keep the latched frame geometry and the existing RGB DMA ring. No PIO,
// DMA descriptor, divider or frame trigger is stopped or reprogrammed here.
// Core 0 blocks the only pixel producer until core 1 returns to normal IRQs.
void __no_inline_not_in_flash_func(board_display_flash_poll)(void){
    if(lcd_pio->irq & 2u){
        hw_clear_bits(&lcd_pio->irq,2u);
        frame_count++;
        frame_time_us=time_us_32()+display_offset_us;
        last_isr_us=frame_time_us-display_offset_us;
        dma_irqn_acknowledge_channel(2,lcd_dma2);
        nula_completed=-1;
        for(unsigned i=0;i<NULA_SCAN_ROWS;i++){
            arc_scan(i,nula_scan_pixels[i]);
            nula_scan_pixels[i][NULA_SCAN_WORDS-1]=0;
        }
        return;
    }
    if(!dma_irqn_get_channel_status(2,lcd_dma2))return;
    dma_irqn_acknowledge_channel(2,lcd_dma2);
    // As in the normal ISR, retire a slot only after its last repeated row.
    // Both the reader and destination are in SRAM. No other IRQ can preempt
    // the copy. Keep at least two rows of lead even if events coalesced.
    int completed=(int)nula_active_source()-1;
    while(nula_completed<completed){
        unsigned target=(unsigned)++nula_completed+NULA_SCAN_ROWS;
        if(target>=NULA_FRAME_ROWS || target<nula_active_source()+3)continue;
        uint32_t *dst=nula_scan_pixels[target%NULA_SCAN_ROWS];
        arc_scan(target,dst);
        dst[NULA_SCAN_WORDS-1]=0;
    }
}
