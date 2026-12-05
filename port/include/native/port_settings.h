#ifndef PORT_SETTINGS_H
#define PORT_SETTINGS_H

/* Runtime settings for the native port.
 * ae_vanilla_mode() returns true when the port must behave identically to the
 * PS1 original (trace-compatible, no QoL skips). */
int ae_vanilla_mode(void);
void ae_set_vanilla_mode(int on);

#endif
