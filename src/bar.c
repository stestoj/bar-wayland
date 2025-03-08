#define _GNU_SOURCE

#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <string.h>
#include <pango/pangocairo.h>
#include <wayland-client.h>
#include <wayland-client-protocol.h>
#include <ctype.h>
#include <stdbool.h>
#include <limits.h>
#include <poll.h>
#include "layer_shell_client.h"

#define WIDTH 2560
#define HEIGHT 37
#define PIXEL_PADDING 4
#define FONT_SIZE 12
#define OUTPUT_SIZE 4
#define VERSION "0.1"

struct monitor_t {
    struct wl_output *output;
    char name[256];
};

struct wayland_client {
    struct wl_compositor *compositor;
    struct wl_shm *shm;
    struct wl_shm_pool *shm_pool;
    struct wl_seat *seat;
    struct wl_keyboard *keyboard;
    struct zwlr_layer_shell_v1 *layer_shell;
    struct wl_surface *wl_surface[OUTPUT_SIZE];
    struct wl_buffer *buffer[OUTPUT_SIZE];
    struct zwlr_layer_surface_v1 *bar[OUTPUT_SIZE];
    struct monitor_t monitor[OUTPUT_SIZE];
};

struct character {
    PangoAttribute *foreground;
    PangoAttribute *underline;
    PangoRectangle ink;
    PangoRectangle logical;
    int descent;
    int ascent;
    int baseline;
};

cairo_t *context = NULL;
cairo_surface_t *target = NULL;
struct character chars[512];
PangoFontDescription *desc = NULL;
PangoLayout *layout = NULL;
size_t text_size = 0;
unsigned char *pool = NULL;
int current_monitor = 0;
int next_monitor = 0;
int bar_pos = ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP;
unsigned int background = 0xFFFFFF;
unsigned int foreground = 0x000000;
unsigned int underline = -1;
unsigned int underline_px = 0;
unsigned int vertical_offset = 0;
unsigned int output_num = 0;
double b_r = 0xFF / 255.0;
double b_g = 0xFF / 255.0;
double b_b = 0xFF / 255.0;
double f_r = 0x00 / 255.0;
double f_g = 0x00 / 255.0;
double f_b = 0x00 / 255.0;
double u_r = 0;
double u_g = 0;
double u_b = 0;

static void global(void *data, struct wl_registry *registry, uint32_t name, const char *interface, uint32_t version){
    struct wayland_client *client = data;
    if(strcmp(interface, wl_compositor_interface.name) == 0){
        client->compositor = wl_registry_bind(registry, name, &wl_compositor_interface, version);
    } else if(strcmp(interface, wl_shm_interface.name) == 0){
       client->shm = wl_registry_bind(registry, name, &wl_shm_interface, version);
    } else if(strcmp(interface, zwlr_layer_shell_v1_interface.name) == 0){
        client->layer_shell = wl_registry_bind(registry, name, &zwlr_layer_shell_v1_interface, version);
    } else if(strcmp(interface, wl_seat_interface.name) == 0){
        client->seat = wl_registry_bind(registry, name, &wl_seat_interface, version);
    } else if(strcmp(interface, wl_output_interface.name) == 0){
        client->monitor[output_num].output = wl_registry_bind(registry, name, &wl_output_interface, version);
        output_num += 1;
    }
}

static void global_remove(void *data, struct wl_registry *registry, uint32_t name){
    wl_registry_destroy(registry);
}

static void seat_capabilities(void *data, struct wl_seat *seat, uint32_t capabilities){
    struct wayland_client *client = data;
    if((capabilities & WL_SEAT_CAPABILITY_KEYBOARD) == 2){
        client->keyboard = wl_seat_get_keyboard(seat);
    }

}

static void seat_name(void *data, struct wl_seat *seat, const char *name){}


static void layer_surface_configure(void *data, struct zwlr_layer_surface_v1 *surface, unsigned int serial, unsigned int w, unsigned int h){
    zwlr_layer_surface_v1_ack_configure(surface, serial);
}

static void description(void *data, struct wl_output *output, const char *desc){
}

static void done(void *data, struct wl_output *output){

}

static void geometry(void *data, struct wl_output *output, int x, int y, int physical_width, int physical_height, int subpixel, const char *make, const char *model, int transform){
}

static void mode(void *data, struct wl_output *output, unsigned int flags, int width, int height, int refresh){

}

static void name(void *data, struct wl_output *output, const char *name){
    struct wayland_client *client = data;
    strcpy(client->monitor[output_num].name, name);
    output_num += 1;
}

static void scale(void *data, struct wl_output *output, int factor){

}

static void layer_surface_closed(void *data, struct zwlr_layer_surface_v1 *surface){
    zwlr_layer_surface_v1_destroy(surface);
}

static const struct wl_registry_listener registry_listener = {
    .global = global,
    .global_remove = global_remove,
};

static const struct wl_seat_listener seat_listener = {
    .capabilities = seat_capabilities,
    .name = seat_name,
};

static const struct wl_keyboard_listener keyboard_listener = {

};

static const struct zwlr_layer_surface_v1_listener layer_surface_listener = {
    .configure = layer_surface_configure,
    .closed = layer_surface_closed,
};

static const struct wl_output_listener output_listener = {
    .description = description,
    .done = done,
    .geometry = geometry,
    .mode = mode,
    .name = name,
    .scale = scale
};

static int get_random_file(size_t pool_size){
    int fd = memfd_create("buffer", 0);
    ftruncate(fd, pool_size);
    return fd;
}

int get_width(char *text){
    char *p = text;
    char *end = NULL;
    int width = 0;
    while(*p != '\n'){
        if(p[0] == '{' && (end = strchr(p, '}'))){
            p += 1;
            while(p < end){
                while(isspace(*p)){
                    p += 1;
                }
                switch(*p++){
                    case 'O':{
                        int padding = strtoul(p, NULL, 10);
                        width += padding;
                        break;
                    }
                    case 'l': return width;
                    case 'c': return width;
                    case 'r': return width;
                    case 'S': return width;
                    default:
                        p = end;
                }
            }
            p += 1;
        } else{
            int w = 0, h = 0;
            char string[2];
            string[0] = *p;
            string[1] = '\0';
            pango_layout_set_text(layout, string, -1);
            pango_layout_get_pixel_size(layout, &w, &h);
            width += w;
            p += 1;
        }
    }
    return width;
}

static void init_bar(struct wl_display *display, struct wayland_client *client){
    client->bar[current_monitor] = zwlr_layer_shell_v1_get_layer_surface(client->layer_shell, client->wl_surface[current_monitor], client->monitor[current_monitor].output, ZWLR_LAYER_SHELL_V1_LAYER_TOP, "bar");
    zwlr_layer_surface_v1_set_size(client->bar[current_monitor], WIDTH, HEIGHT);
    zwlr_layer_surface_v1_set_anchor(client->bar[current_monitor], bar_pos);
    zwlr_layer_surface_v1_set_exclusive_zone(client->bar[current_monitor], HEIGHT);
    zwlr_layer_surface_v1_add_listener(client->bar[current_monitor], &layer_surface_listener, NULL);

    wl_surface_commit(client->wl_surface[current_monitor]);
    wl_display_dispatch(display);
}

void parse_text(char *text, struct wayland_client *client, struct wl_display *display){
    int font_size = FONT_SIZE;
    int index = 0;
    int left_origin = 0, center_origin = 0, right_origin = WIDTH;
    int x_origin = 0;
    int y_origin = 0;
    char *p = text;
    char *text_end = text;
    char *end = NULL;
    PangoAttrList *attribute_list = pango_attr_list_new();
    PangoAlignment alignment = PANGO_ALIGN_LEFT;
    int attribute_index = 0;
    unsigned int bg = -1;
    double a = -1;
    double b = -1;
    double c = -1;
    double tu_r = -1;
    double tu_g = -1;
    double tu_b = -1;
    memset(chars, 0, 512 * sizeof(struct character));
    unsigned int text_underline = -1;
    unsigned int text_underline_px = 1;

    if(underline_px > 0){
        text_underline_px = underline_px;
    }

    if(layout != NULL){
        g_object_unref(layout);
    }

    layout = pango_cairo_create_layout(context);
    pango_layout_set_font_description(layout, desc);
    while(*p != '\n'){
        if(p[0] == '{' && p[1] != '{' && (end = strchr(p, '}'))){
            p += 1;

            while(p < end){
                while(isspace(*p)){
                    p += 1;
                }
                char *begin = p;
                switch(*(p++)){
                    case 'B':{
                        if(*p != '-'){
                            bg = strtoul(p + 1, NULL, 16);
                            a = (bg >> 16) & 0xff;
                            b = (bg >> 8) & 0xff;
                            c = bg & 0xff;
                        } else if (*p == '-'){
                            bg = -1;
                        }
                        break;

                    }
                    case 'F':{
                        if(*p != '-'){
                            unsigned int fg = strtoul(p + 1, NULL, 16);
                            uint8_t d = (fg >> 16) & 0xff;
                            uint8_t e = (fg >> 8) & 0xff;
                            uint8_t f = fg & 0xff;
                            uint16_t red = (d << 8);
                            uint16_t green = (e << 8);
                            uint16_t blue = (f << 8);
                            attribute_index += 1;
                            chars[index].foreground = pango_attr_foreground_new(red, green, blue);
                            chars[index].foreground->start_index = 0;
                            chars[index].foreground->end_index = INT_MAX - attribute_index;
                            pango_attr_list_insert(attribute_list, chars[index].foreground);
                            pango_layout_set_attributes(layout, attribute_list);
                        } else if(*p == '-'){
                            pango_attr_list_update(attribute_list, 0, INT_MAX - attribute_index, 0);
                        }
                        break;
                    }
                    case 'O':{
                        int padding = strtoul(p, NULL, 10);
                        if(bg != -1){
                            cairo_set_source_rgb(context, a / 255.0, b / 255.0, c / 255.0);
                        } else {
                            cairo_set_source_rgb(context, b_r, b_g, b_b);
                        }
                        cairo_rectangle(context, x_origin, 0, padding, HEIGHT - underline_px);
                        cairo_fill(context);
                        cairo_set_source_rgb(context, f_r, f_g, f_b);
                        x_origin += padding;
                        break;
                    }
                    case 'f':{
                        if(*p != '-'){
                            int t = 0;
                            char temp[64];
                            while(p < end){
                                if(*p == ':'){
                                    font_size = strtoul(p + 1, NULL, 10);
                                    break;
                                }
                                temp[t] = *p;
                                p += 1;
                                t += 1;
                            }
                            temp[t] = '\0';
                            pango_font_description_set_family(desc, temp);
                            pango_font_description_set_size(desc, font_size * PANGO_SCALE);
                            pango_layout_set_font_description(layout, desc);
                        } else {
                            font_size = FONT_SIZE;
                            pango_font_description_set_family(desc, "Noto Sans Mono");
                            pango_font_description_set_size(desc, FONT_SIZE * PANGO_SCALE);
                            pango_layout_set_font_description(layout, desc);
                        }
                        break;
                    }
                    case 'l':{
                        cairo_set_source_rgb(context, b_r, b_g, b_b);
                        cairo_rectangle(context, 0, 0, left_origin, HEIGHT);
                        cairo_fill(context);
                        if(underline != -1){
                            cairo_set_source_rgb(context, u_r, u_g, u_b);
                            cairo_rectangle(context, 0, HEIGHT - underline_px, left_origin, underline_px);
                            cairo_fill(context);

                        }
                        cairo_set_source_rgb(context, f_r, f_g, f_b);
                        left_origin = 0;
                        x_origin = left_origin;
                        alignment = PANGO_ALIGN_LEFT;
                        break;
                    }
                    case 'c':{
                        cairo_set_source_rgb(context, b_r, b_g, b_b);
                        cairo_rectangle(context, WIDTH / 2, 0, center_origin, HEIGHT);
                        cairo_fill(context);
                        if(underline != -1){
                            cairo_set_source_rgb(context, u_r, u_g, u_b);
                            cairo_rectangle(context, WIDTH / 2, HEIGHT - underline_px, center_origin, underline_px);
                            cairo_fill(context);

                        }
                        cairo_set_source_rgb(context, f_r, f_g, f_b);
                        center_origin = 0;
                        x_origin = WIDTH / 2;
                        alignment = PANGO_ALIGN_CENTER;
                        break;
                    }
                    case 'r':{
                        cairo_set_source_rgb(context, b_r, b_g, b_b);
                        cairo_rectangle(context, right_origin, 0, WIDTH, HEIGHT);
                        cairo_fill(context);
                        right_origin = WIDTH;
                        right_origin -= get_width(end + 1);
                        if(underline != -1){
                            cairo_set_source_rgb(context, u_r, u_g, u_b);
                            cairo_rectangle(context, right_origin, HEIGHT - underline_px, WIDTH, underline_px);
                            cairo_fill(context);

                        }
                        cairo_set_source_rgb(context, f_r, f_g, f_b);
                        x_origin = right_origin;
                        alignment = PANGO_ALIGN_RIGHT;
                        break;
                    }
                    case 'U':{
                        if(*p != '-'){
                            text_underline = strtoul(p + 1, NULL, 16);
                            tu_r = (text_underline >> 16) & 0xff;
                            tu_g = (text_underline >> 8) & 0xff;
                            tu_b = text_underline & 0xff;

                        } else if(*p == '-'){
                            text_underline = -1;
                        }
                        break;
                    }
                    case 'S':{ 
                        if(client->bar[current_monitor] == NULL){
                            init_bar(display, client);
                        }
                        if(index != 0){
                            wl_surface_attach(client->wl_surface[current_monitor], client->buffer[current_monitor], 0, 0);
                            wl_surface_damage_buffer(client->wl_surface[current_monitor], 0, 0, WIDTH, HEIGHT);
                            wl_surface_commit(client->wl_surface[current_monitor]);
                            cairo_destroy(context);
                        }
                        if(*p == '+' && next_monitor < (output_num - 1)){
                            next_monitor += 1;
                            pool += WIDTH * HEIGHT * PIXEL_PADDING * next_monitor;
                        } else if(*p == '-' && next_monitor > 0){
                            pool -= WIDTH * HEIGHT * PIXEL_PADDING * next_monitor;
                            next_monitor -= 1;
                        } else if(*p == 'n'){
                            char name[256];
                            int i = 0;
                            p += 1;
                            while(*p != '}'){
                                name[i] = *p;
                                p += 1;
                                i += 1;
                            }
                            name[i] = '\0';
                            for(int i = 0; i < output_num; ++i){
                                if(strcmp(name, client->monitor[i].name) == 0){
                                    next_monitor = i;
                                    if(next_monitor < current_monitor){
                                        pool -= WIDTH * HEIGHT * PIXEL_PADDING * next_monitor;
                                    } else {
                                        pool += WIDTH * HEIGHT * PIXEL_PADDING * next_monitor;
                                    }
                                    break;
                                }
                            }
                        }
                        current_monitor = next_monitor;
                        target = cairo_image_surface_create_for_data(pool, CAIRO_FORMAT_RGB24, WIDTH, HEIGHT, WIDTH * PIXEL_PADDING);
                        context = cairo_create(target);
                        cairo_surface_destroy(target);
                        cairo_set_source_rgb(context, b_r, b_g, b_b);
                        cairo_paint(context);
                        if(underline != -1){
                            cairo_set_source_rgb(context, u_r, u_g, u_b);
                            cairo_rectangle(context, 0, HEIGHT - underline_px, WIDTH, underline_px);
                            cairo_fill(context);
                        }
                        cairo_set_source_rgb(context, f_r, f_g, f_b);
                        x_origin = 0;
                        y_origin = 0;
                        left_origin = 0, center_origin = 0, right_origin = WIDTH;
                        text_end += (text_size - 1);
                        text_size = text_end - end;
                        text_end = end;
                        break;
                    }
                    default:
                        p = end;
                }
            }
            p += 1;
        } else {
            char string[2];
            string[0] = *p;
            string[1] = '\0';

            pango_layout_set_text(layout, string, -1);
            pango_layout_get_pixel_extents(layout, &chars[index].ink, &chars[index].logical);
            PangoContext *pango_context = pango_layout_get_context(layout);
            PangoFontMetrics *font_metrics = pango_context_get_metrics(pango_context, desc, pango_language_get_default());
            chars[index].ascent = font_metrics->ascent / PANGO_SCALE;
            chars[index].descent = font_metrics->descent / PANGO_SCALE;
            chars[index].baseline = pango_layout_get_baseline(layout) / PANGO_SCALE;
            y_origin = (HEIGHT - chars[index].logical.height) / 2;
            if(alignment == PANGO_ALIGN_LEFT){
                left_origin += chars[index].logical.width;
            } else if(alignment == PANGO_ALIGN_CENTER){
                center_origin += chars[index].logical.width;
            }
            if(bg != -1){
                cairo_set_source_rgb(context, a / 255.0, b / 255.0, c / 255.0);
                cairo_rectangle(context, x_origin, 0, chars[index].logical.width, HEIGHT - underline_px);
                cairo_fill(context);
                cairo_set_source_rgb(context, f_r, f_g, f_b);
            }
            if(text_underline != -1){
                cairo_set_source_rgb(context, tu_r / 255.0, tu_g / 255.0, tu_b / 255.0);
                cairo_rectangle(context, x_origin, HEIGHT - text_underline_px, chars[index].logical.width, text_underline_px);
                cairo_fill(context);
                cairo_set_source_rgb(context, f_r, f_g, f_b);
            }
            cairo_move_to(context, x_origin, y_origin + vertical_offset);
            pango_cairo_show_layout(context, layout);
            x_origin += chars[index].logical.width;
            index += 1;
            p += 1;
        }
    }

}


/* May be used in the future */
static int get_sway_socket(){
    struct sockaddr_un addr = {0};

    /* Create socket for client */
    int sock_fd = socket(AF_UNIX, SOCK_STREAM, 0);

    /* Name socket server will use */
    addr.sun_family = AF_UNIX;
    strlcpy(addr.sun_path, getenv("SWAYSOCK"), sizeof(addr.sun_path));
    int result = connect(sock_fd, (struct sockaddr *)&addr, sizeof(struct sockaddr_un));

    if(result == -1){
        perror("Client connect failed\n");
        exit(1);
    }

    return sock_fd;
}

static void draw_bar(struct wl_display *display, struct wayland_client *client){
    char text[512] = {0};
    unsigned char *begin = pool;
    struct pollfd polling;
    polling.fd = STDIN_FILENO;
    polling.events = POLLIN;

 
    // Set the default font
    desc = pango_font_description_new();
    pango_font_description_set_family(desc, "Noto Sans Mono");
    pango_font_description_set_style(desc, PANGO_STYLE_NORMAL);
    pango_font_description_set_variant(desc, PANGO_VARIANT_NORMAL);
    pango_font_description_set_size(desc, FONT_SIZE * PANGO_SCALE);

    while(true){
        if(poll(&polling, 1, -1) > 0){
            // Check for input
            if(polling.revents & POLLIN){
                cairo_set_source_rgb(context, b_r, b_g, b_b);
                cairo_paint(context);
                if(underline != -1){
                    cairo_set_source_rgb(context, u_r, u_g, u_b);
                    cairo_rectangle(context, 0, HEIGHT - underline_px, WIDTH, underline_px);
                    cairo_fill(context);

                }
                cairo_set_source_rgb(context, f_r, f_g, f_b);
                text_size = read(STDIN_FILENO, text, 512);
                if(text_size == 0){
                    break;
                }
                parse_text(text, client, display);
                if(client->bar[current_monitor] == NULL){
                    init_bar(display, client);
                }
                wl_surface_attach(client->wl_surface[current_monitor], client->buffer[current_monitor], 0, 0);
                wl_surface_damage_buffer(client->wl_surface[current_monitor], 0, 0, WIDTH, HEIGHT);
                wl_surface_commit(client->wl_surface[current_monitor]);
                wl_display_dispatch(display);

                current_monitor = 0;
                next_monitor = 0;
                pool = begin;
                cairo_destroy(context);
                target = cairo_image_surface_create_for_data(pool, CAIRO_FORMAT_RGB24, WIDTH, HEIGHT, WIDTH * PIXEL_PADDING);
                context = cairo_create(target);
                cairo_surface_destroy(target);
            }
            // No input
            if(polling.revents & POLLHUP){
                break;
            }
        }
    }

}

void init_wayland(struct wl_display *display, struct wayland_client *client){
    struct wl_registry *registry = wl_display_get_registry(display);
    wl_registry_add_listener(registry, &registry_listener, client);
    wl_display_roundtrip(display);
    for(int i = 0; i < output_num; ++i){
        wl_output_add_listener(client->monitor[i].output, &output_listener, client);
        client->wl_surface[i] = wl_compositor_create_surface(client->compositor);
        wl_surface_commit(client->wl_surface[i]);
    }
    output_num = 0;
    wl_display_dispatch(display);
}

int main(int argc, char **argv){
    int ch;
    unsigned int font_size = FONT_SIZE;
    struct wl_display *display = NULL;
    struct wayland_client client = {0};
    struct wl_output *output = NULL;
    display = wl_display_connect(NULL);

    init_wayland(display, &client);

    int fd = get_random_file(WIDTH * HEIGHT * PIXEL_PADDING * output_num);
    client.shm_pool = wl_shm_create_pool(client.shm, fd, WIDTH * HEIGHT * PIXEL_PADDING * output_num);
    for(int i = 0; i < output_num; ++i){
        client.buffer[i] = wl_shm_pool_create_buffer(client.shm_pool, WIDTH * HEIGHT * PIXEL_PADDING * i, WIDTH, HEIGHT, WIDTH * PIXEL_PADDING, WL_SHM_FORMAT_ARGB8888);
    }
    pool = mmap(NULL, WIDTH * HEIGHT * PIXEL_PADDING * output_num, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    target = cairo_image_surface_create_for_data(pool, CAIRO_FORMAT_RGB24, WIDTH, HEIGHT, WIDTH * PIXEL_PADDING);
    context = cairo_create(target);
    cairo_surface_destroy(target);

    while ((ch = getopt(argc, argv, "hu:f:B:F:U:o:bO:")) != -1) {
        switch (ch) {
            case 'h':
                printf ("bar version %s\n", VERSION);
                printf ("usage: %s [-h | -f | -u | -B | -F | -U | -o | -b]\n"
                        "\t-h Show this help\n"
                        "\t-f Set the font name to use\n"
                        "\t-u Set the underline/overline height in pixels\n"
                        "\t-B Set background color in #RRGGBB\n"
                        "\t-F Set foreground color in #RRGGBB\n"
                        "\t-U Set underline color in #RRGGBB\n"
                        "\t-o Add a vertical offset to the text, it can be negative\n"
                        "\t-b Put the bar at the bottom of the screen\n", argv[0]);
                exit (EXIT_SUCCESS);
            case 'u': underline_px = strtoul(optarg, NULL, 10); break;
            case 'f':{
                char string[256];
                int i = 0;
                char *p = optarg;
                while(*p != ':'){
                    string[i] = *p;
                    p += 1;
                    i += 1;
                }
                string[i] = '\0';
                int font_size = strtoul(p + 1, NULL, 10);
                pango_font_description_set_family(desc, string);
                pango_font_description_set_style(desc, PANGO_STYLE_NORMAL);
                pango_font_description_set_variant(desc, PANGO_VARIANT_NORMAL);
                if(font_size >= 0){
                    pango_font_description_set_size(desc, font_size * PANGO_SCALE);

                }
                break;
            }
            case 'B':{
                background = strtoul(optarg + 1, NULL, 16);
                b_r = ((background >> 16) & 0xff) / 255.0;
                b_g = ((background >> 8) & 0xff) / 255.0;
                b_b = (background & 0xff) / 255.0;
                break;
            }
            case 'F':{
                foreground = strtoul(optarg + 1, NULL, 16);
                f_r = ((foreground >> 16) & 0xff) / 255.0;
                f_g = ((foreground >> 8) & 0xff) / 255.0;
                f_b = (foreground & 0xff) / 255.0;
                break;
            }
            case 'U':{
                underline = strtoul(optarg + 1, NULL, 16);
                u_r = ((underline >> 16) & 0xff) / 255.0;
                u_g = ((underline >> 8) & 0xff) / 255.0;
                u_b = (underline & 0xff) / 255.0;
                if(underline_px == 0){
                    underline_px = 4; // Set default
                }
                break;
            }
            case 'o':{
                vertical_offset = strtoul(optarg, NULL, 10);
                break;
            }
            case 'b':{
                bar_pos = ZWLR_LAYER_SURFACE_V1_ANCHOR_BOTTOM;
                break;
            }
            case 'O':{
                for(int i = 0; i < output_num; ++i){
                    if(strcmp(optarg, client.monitor[i].name) == 0){
                        output = client.monitor[i].output;
                        current_monitor = i;
                        next_monitor = i;
                        break;
                    }
                }
                break;
            }
        }
    }

    draw_bar(display, &client);

    while(wl_display_dispatch(display) != -1);

    return 0;
}
