/* Drives the pointer and keyboard of a nested KWin (never the real one: see run.sh).
 * Usage: fakeinput <command>...   commands: to X Y | by DX DY STEPS | down | up | press KEYCODE | release KEYCODE | wait MS */
#include "fake-input-client.h"

#include <linux/input-event-codes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static struct org_kde_kwin_fake_input *input;

static void on_global(void *data, struct wl_registry *registry, uint32_t name, const char *interface, uint32_t version)
{
    if (strcmp(interface, org_kde_kwin_fake_input_interface.name) == 0) {
        input = wl_registry_bind(registry, name, &org_kde_kwin_fake_input_interface, version < 4 ? version : 4);
    }
}
static void on_remove(void *data, struct wl_registry *registry, uint32_t name) { }
static const struct wl_registry_listener listener = {on_global, on_remove};

int main(int argc, char **argv)
{
    struct wl_display *display = wl_display_connect(NULL);
    if (!display) {
        return fprintf(stderr, "no Wayland display\n"), 1;
    }
    wl_registry_add_listener(wl_display_get_registry(display), &listener, NULL);
    wl_display_roundtrip(display);
    if (!input) {
        return fprintf(stderr, "no fake input\n"), 1;
    }
    org_kde_kwin_fake_input_authenticate(input, "peeksable-test", "nested session test");
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "to") && i + 2 < argc) {
            org_kde_kwin_fake_input_pointer_motion_absolute(input, wl_fixed_from_int(atoi(argv[i + 1])), wl_fixed_from_int(atoi(argv[i + 2])));
            i += 2;
        } else if (!strcmp(argv[i], "by") && i + 3 < argc) {
            const int steps = atoi(argv[i + 3]);
            for (int step = 0; step < steps; ++step) {
                org_kde_kwin_fake_input_pointer_motion(input, wl_fixed_from_double(atof(argv[i + 1]) / steps), wl_fixed_from_double(atof(argv[i + 2]) / steps));
                wl_display_flush(display);
                usleep(4000);
            }
            i += 3;
        } else if (!strcmp(argv[i], "down") || !strcmp(argv[i], "up")) {
            org_kde_kwin_fake_input_button(input, BTN_LEFT, !strcmp(argv[i], "down"));
        } else if ((!strcmp(argv[i], "press") || !strcmp(argv[i], "release")) && i + 1 < argc) {
            const int pressed = !strcmp(argv[i], "press");
            org_kde_kwin_fake_input_keyboard_key(input, atoi(argv[++i]), pressed);
        } else if (!strcmp(argv[i], "wait") && i + 1 < argc) {
            wl_display_flush(display);
            usleep(1000 * atoi(argv[++i]));
        } else {
            return fprintf(stderr, "bad command: %s\n", argv[i]), 1;
        }
        wl_display_roundtrip(display);
    }
    return 0;
}
