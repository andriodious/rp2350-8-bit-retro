#pragma once
// VIDC stores red in the low nibble. ST7701's packed PIO table uses
// indices 4 for red, 2 for green, 1 for blue. Index 8 ends a row.
static inline unsigned cockpit_colour(unsigned c){
 return ((c&15)>=5?4u:0u)|((c>>4&15)>=5?2u:0u)|((c>>8&15)>=5?1u:0u);
}
