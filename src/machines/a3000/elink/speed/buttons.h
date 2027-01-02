#pragma once
// Native HID masks, before any desktop relay remapping.
static inline int pilot_speed(unsigned buttons){
 switch(buttons&(2u|8u)){
 case 2:return 114; // B accelerates
 case 8:return 113; // Y decelerates
 default:return 0; // Both or neither releases the speed keys
 }
}
