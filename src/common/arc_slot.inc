// Presto has room to validate the whole upload before replacing the shared
// slot. Never use PSRAM as a flash programming source while XIP is off.
static const char *arc_layout_at(const struct app_header *h,uint32_t offset) {
    uint32_t base=APP_SLOT_XIP+offset;
    if (h->machine != MACHINE_MODEL_A3000) return "select an Acorn A3000 plugin";
    if (h->header_size != sizeof *h || h->image_size < sizeof *h ||
        offset > APP_SLOT_SIZE || h->image_size > APP_SLOT_SIZE-offset || !h->crc) return "invalid A3000 header";
    if (h->disc_size || h->disc_hash) return "use the ADF mounted on SD";
    if (h->stack_size > APP_STACK_SIZE || h->data_size > APP_ARC_RAM_MAX ||
        h->bss_size > APP_ARC_RAM_MAX - h->data_size ||
        ((h->data_size || h->bss_size) && h->ram_base != APP_ARC_RAM_BASE))
        return "invalid A3000 memory layout";
    if (h->data_size && (h->data_load < base + sizeof *h ||
        !in_image(base,h->data_load,h->data_size,h->image_size)))
        return "invalid initial data";
    const uintptr_t entry[] = {(uintptr_t)h->boot_image,(uintptr_t)h->init,(uintptr_t)h->frame,
                               (uintptr_t)h->command,(uintptr_t)h->program_json};
    for (unsigned i=0;i<sizeof entry/sizeof entry[0];i++) {
        uintptr_t p=entry[i];
        if (p && (!(p&1) || p < base + sizeof *h ||
                  !in_image(base,p-1,2,h->image_size))) return "invalid Thumb entry point";
    }
    return NULL;
}
