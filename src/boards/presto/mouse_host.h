#pragma once
#include "btstack.h"
#include "presto_bluetooth.h"
const char *mouse_host_boot_status(void);
void mouse_host_init(const btstack_link_key_db_t *);
bool mouse_host_owns(const bd_addr_t);
bool mouse_host_saved(void);
bool mouse_host_save(bd_addr_t,link_key_t,link_key_type_t,const btstack_link_key_db_t *);
bool mouse_host_delete(bd_addr_t);
bool mouse_host_event(uint8_t *,uint16_t);
bool mouse_host_busy(void);
void mouse_host_frame(bool);
int mouse_host_command(const char *,bool,const btstack_link_key_db_t *);
void mouse_host_json(char *,size_t);
void mouse_host_state(bluetooth_setup_state_t *);
