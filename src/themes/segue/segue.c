#include "aarambh/theme_kit.h"

/*
 * One large logo, a thin line and a list of names on black. The layout follows
 * Segue for GRUB (MIT, https://github.com/irisblur17/grub-segue); the motion
 * is Aarambh's.
 */

#define SEGUE_LINE        0x3a3a3a
#define SEGUE_IDLE        0x8a8a8a
#define SEGUE_TITLES      3
#define SEGUE_LOGO_X      512.0f
#define SEGUE_LOGO_SIZE   164.0f
#define SEGUE_LINE_X      640.0f
#define SEGUE_TEXT_X      670.0f
#define SEGUE_ROW         50.0f
#define SEGUE_MARKER      24.0f
#define SEGUE_SLIDE       12.0f

#define SEGUE_LINE_MS     650.0f
#define SEGUE_ROW_DELAY   220.0f
#define SEGUE_ROW_STEP    90.0f
#define SEGUE_ROW_MS      420.0f

/* Where ui_launch_splash_draw puts its logo, and when it starts to show. */
#define SPLASH_START      (AARAMBH_LAUNCH_MS * 0.55f)
#define SPLASH_RISE       0.03f
#define SPLASH_LOGO_SIZE  0.2f
#define SPLASH_LOGO_Y     0.3f

typedef struct {
    Face titles[SEGUE_TITLES];
    Face letter;
    Face hint;
    Face list;
    Face splash;
    Image backdrop;
    Image logos[AARAMBH_MAX_ENTRIES];
} SegueTheme;

static SegueTheme segue;

/* Some logos are partly transparent inside; here every one is solid white. */
static void make_solid(Image *solid, const Image *logo)
{
    int count = logo->width * logo->height;
    int i;

    if (!image_alloc(solid, logo->width, logo->height)) {
        return;
    }

    for (i = 0; i < count; i++) {
        UINT32 coverage = (logo->pixels[i] >> 24) * 3;

        if (coverage > 255) {
            coverage = 255;
        }
        solid->pixels[i] = (coverage << 24) | COLOR_WHITE;
    }
}

static void segue_load(const ThemeContext *context)
{
    const Image *screen = context->screen;
    int i;

    face_init(&segue.titles[0], context->font_regular, kit_s(screen, 25));
    face_init(&segue.titles[1], context->font_regular, kit_s(screen, 19));
    face_init(&segue.titles[2], context->font_regular, kit_s(screen, 14));
    face_init(&segue.letter, context->font_bold, kit_s(screen, SEGUE_LOGO_SIZE));
    face_init(&segue.hint, context->font_regular, kit_s(screen, 14));
    face_init(&segue.list, context->font_regular, kit_s(screen, 20));
    face_init(&segue.splash, context->font_regular, kit_s(screen, 40));

    kit_backdrop(&segue.backdrop, screen, COLOR_BLACK, COLOR_BLACK);

    for (i = 0; i < context->entry_count; i++) {
        if (entry_has_logo(&context->entries[i])) {
            make_solid(&segue.logos[i], &context->entries[i].logo);
        }
    }
}

/* 0..1, running a little past 1 before it settles there. */
static float ease_settle(float progress)
{
    float back = progress - 1.0f;

    return 1.0f + 3.6f * back * back * back + 2.6f * back * back;
}

/* The logo moves to the middle of the screen before the splash appears. */
static float launch_travel(const ThemeFrame *frame)
{
    if (!frame->launching) {
        return 0.0f;
    }

    return ease_in_out_cubic(frame->launch_elapsed / SPLASH_START);
}

static float row_center(const Image *screen, const ThemeContext *context, float index)
{
    return screen->height / 2.0f
        + (index - (context->entry_count - 1) / 2.0f) * kit_s(screen, SEGUE_ROW);
}

/* The line grows from its middle; the marker stretches while it travels. */
static void draw_line_and_marker(const ThemeContext *context, const ThemeFrame *frame, int alpha)
{
    Image *screen = context->screen;
    float grown = ease_in_out_cubic(frame->intro_elapsed / SEGUE_LINE_MS);
    float length = context->entry_count * kit_s(screen, SEGUE_ROW) * grown;
    float width = kit_s(screen, 1.5f);
    float between = frame->position - (int)frame->position;
    float marker = kit_s(screen, SEGUE_MARKER) * (1.0f + 3.2f * between * (1.0f - between));
    float x = kit_x(screen, SEGUE_LINE_X);
    float y = row_center(screen, context, frame->position);

    draw_round_rect(screen, x, (screen->height - length) / 2, width, length, width / 2, 0,
                    SEGUE_LINE, alpha);
    draw_round_rect(screen, x - width / 2, y - marker * grown / 2, width * 2, marker * grown,
                    width, 0, COLOR_WHITE, (int)(alpha * grown));
}

static void draw_names(const ThemeContext *context, const ThemeFrame *frame, int alpha,
                       float travel)
{
    Image *screen = context->screen;
    float left = kit_x(screen, SEGUE_TEXT_X);
    float room = screen->width - left - kit_x(screen, 60);
    int i;

    for (i = 0; i < context->entry_count; i++) {
        const Entry *entry = &context->entries[i];
        Face *face = kit_fit(segue.titles, SEGUE_TITLES, entry->title, room);
        float weight = kit_weight(frame, i);
        float shown = ease_out_cubic((frame->intro_elapsed - SEGUE_ROW_DELAY - i * SEGUE_ROW_STEP)
                                     / SEGUE_ROW_MS);
        float x = left + kit_s(screen, SEGUE_SLIDE) * (weight - 1.5f * (1.0f - shown))
            + kit_s(screen, 30) * travel;
        int baseline = (int)(row_center(screen, context, (float)i) + face->ascent * 0.38f);
        int row_alpha = (int)(alpha * shown);

        draw_text(screen, face, x, baseline, entry->title, SEGUE_IDLE,
                  (int)(row_alpha * (1.0f - weight)));
        draw_text(screen, face, x, baseline, entry->title, COLOR_WHITE,
                  (int)(row_alpha * weight));
    }
}

/* The logo in its place beside the line, or on its way to the splash's. */
static void draw_logo(const ThemeContext *context, const ThemeFrame *frame, int index,
                      float travel)
{
    Image *screen = context->screen;
    const Entry *entry = &context->entries[index];
    float offset = index - frame->position;
    float shown = clampf((1.0f - absf(offset) - 0.42f) / 0.58f, 0.0f, 1.0f);
    float intro = ease_out_cubic((frame->intro_elapsed - SEGUE_ROW_DELAY) / SEGUE_LINE_MS);
    float scale;
    float size;
    float x;
    float y;
    int alpha;

    if (index == frame->selected && travel > shown) {
        shown = travel;
    } else if (index != frame->selected) {
        shown *= 1.0f - travel;
    }

    if (shown <= 0.0f) {
        return;
    }

    scale = (0.55f + 0.45f * ease_settle(shown)) * (0.8f + 0.2f * intro);
    size = kit_s(screen, SEGUE_LOGO_SIZE) * scale;
    x = kit_x(screen, SEGUE_LOGO_X) - size / 2;
    y = screen->height / 2.0f - size / 2 + offset * kit_s(screen, 70) * (1.0f - travel);
    alpha = (int)(clampf(shown * 1.5f, 0.0f, 1.0f) * intro * 256.0f);

    if (travel > 0.0f) {
        float settled = ease_in_out_cubic((frame->launch_elapsed - SPLASH_START)
                                          / AARAMBH_SPLASH_MS);
        float target = (float)(int)(screen->height * SPLASH_LOGO_SIZE);
        float target_x = (screen->width - target) / 2;
        float target_y = screen->height * (SPLASH_LOGO_Y + SPLASH_RISE * (1.0f - settled));

        size += (target - size) * travel;
        x += (target_x - x) * travel;
        y += (target_y - y) * travel;

        /* The splash has no letter for an entry without a logo. */
        if (!entry_has_logo(entry)) {
            alpha = (int)(alpha * (1.0f - travel));
        }
    }

    if (segue.logos[index].pixels != NULL) {
        draw_image_tinted(screen, &segue.logos[index], (int)x, (int)y, (int)size, (int)size,
                          COLOR_WHITE, alpha);
    } else {
        kit_logo(screen, entry, &segue.letter, x, y, size, COLOR_WHITE, alpha);
    }
}

static void segue_render(const ThemeContext *context, const ThemeFrame *frame)
{
    Image *screen = context->screen;
    const Entry *entry = &context->entries[frame->selected];
    KitFade fade = kit_fade(frame);
    UiHintStyle hints = { &segue.hint, SEGUE_IDLE, 0 };
    float travel = launch_travel(frame);
    int menu_alpha = (int)(256.0f * (1.0f - travel) * (1.0f - frame->list));
    int i;

    kit_draw_backdrop(screen, &segue.backdrop);

    draw_line_and_marker(context, frame, menu_alpha);
    draw_names(context, frame, menu_alpha, travel);
    kit_kernel_list(screen, entry, frame, &segue.hint, &segue.list,
                    kit_x(screen, SEGUE_TEXT_X), screen->height / 2.0f - kit_s(screen, 130),
                    kit_x(screen, 480), COLOR_WHITE, COLOR_WHITE, (int)(256.0f * (1.0f - travel)));

    if (frame->status[0] != '\0') {
        kit_text_center(screen, &segue.hint, screen->width / 2.0f,
                        (int)(screen->height - kit_s(screen, 84)), frame->status, SEGUE_IDLE,
                        fade.alpha);
    }
    kit_hints_center(screen, &hints, (int)(screen->height - kit_s(screen, 40)), entry, frame, 1,
                     fade.alpha * 150 / 256);

    kit_splash(context, frame, &segue.splash, &segue.hint, &segue.backdrop, COLOR_WHITE,
               SEGUE_IDLE);

    for (i = 0; i < context->entry_count; i++) {
        draw_logo(context, frame, i, travel);
    }
}

static const EditColors segue_edit = { 0x101010, 0x000000, 0xffffff, 0xffffff, 0x8a8a8a, EDIT_FRAME_CARD };

const Theme segue_theme = {
    .name = "segue",
    .list_rows = KIT_LIST_ROWS,
    .vertical_navigation = 1,
    .down_opens_list = 0,
    .edit = &segue_edit,
    .load = segue_load,
    .render = segue_render
};
