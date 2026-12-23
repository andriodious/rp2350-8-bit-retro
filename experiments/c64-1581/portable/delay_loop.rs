// Execute only the ROM DEX/BNE pairs, ending at the same instruction
// boundary as the interpreter even when an IEC slice splits the pair.
#[inline(never)]
fn skip_rom_delay<F: BoardFdc>(core: &mut DriveCore6510, int: &mut IntStatus,
    stop: u64, bus: &mut Bus1581<'_, F>) -> bool {
    if !matches!(core.reg_pc, 0xad37 | 0xad38) || core.is_jammed
        || core.d_bank_base.is_some() || core.d_bank_start != 0
        || core.d_bank_limit != 0 || int.global_pending_int != 0
        || bus.rom[0x2d37..0x2d3b] != [0xca, 0xd0, 0xfd, 0xaa]
    { return false; }
    let end = stop.min(bus.cia.next_alarm_clk());
    if core.clk >= end { return false; }
    let mut pc = core.reg_pc;
    let mut clk = core.clk;
    let mut x = core.reg_x;
    let mut count = 0;
    // No mapped accesses. Finish the current opcode before sampling an
    // alarm or returning to the host, including the taken branch dummy read.
    let (last, info, data) = loop {
        if pc == 0xad37 {
            x = x.wrapping_sub(1);
            core.flag_n = x;
            core.flag_z = x;
            clk += 2;
            count += 1;
            pc = 0xad38;
            if clk >= end { break (0xad37, 0xca, 0xd0); }
        }
        count += 1;
        if core.flag_z == 0 {
            clk += 2;
            pc = 0xad3a;
            break (0xad38, 0xd0, 0xfd);
        }
        clk += 3;
        pc = 0xad37;
        if clk >= end { break (0xad38, 0x1d0, 0xaa); }
    };
    core.reg_pc = pc;
    core.reg_x = x;
    core.clk = clk;
    core.instructions = core.instructions.wrapping_add(count);
    core.last_opcode_addr = last;
    core.last_opcode_info = info;
    int.last_opcode_info_ptr = info;
    *bus.cpu_last_data = data;
    true
}
