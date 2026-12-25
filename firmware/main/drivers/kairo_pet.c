#include "kairo_pet.h"

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    lv_obj_t *root;
    lv_obj_t *head;
    lv_obj_t *body;
    lv_obj_t *left_ear;
    lv_obj_t *right_ear;
    lv_obj_t *left_eye;
    lv_obj_t *right_eye;
    lv_obj_t *mouth;
    lv_obj_t *left_cheek;
    lv_obj_t *right_cheek;
    lv_obj_t *mood;
    uint32_t ticks;
    uint8_t happy_ticks;
    bool blinking;
} kairo_pet_t;

static kairo_pet_t s_pet;

static lv_obj_t *shape(lv_obj_t *parent, int x, int y, int w, int h,
                       uint32_t colour, int radius)
{
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_size(obj, w, h);
    lv_obj_set_style_bg_color(obj, lv_color_hex(colour), 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(obj, radius, 0);
    lv_obj_set_style_border_width(obj, 0, 0);
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    return obj;
}

static void pet_touch_cb(lv_event_t *event)
{
    kairo_pet_t *pet = lv_event_get_user_data(event);
    if (!pet) return;
    lv_event_stop_bubbling(event);
    pet->happy_ticks = 35;
    if (pet->mood) {
        lv_label_set_text(pet->mood, "YAY!");
        lv_obj_clear_flag(pet->mood, LV_OBJ_FLAG_HIDDEN);
    }
}

static void pet_tick_cb(lv_timer_t *timer)
{
    kairo_pet_t *pet = lv_timer_get_user_data(timer);
    if (!pet || !pet->head) return;

    pet->ticks++;
    if (pet->happy_ticks > 0) pet->happy_ticks--;

    /* A short blink every few seconds; a tap makes the pet visibly happy. */
    const bool blink = (pet->ticks % 43U) < 2U;
    if (blink != pet->blinking) {
        pet->blinking = blink;
        lv_obj_set_height(pet->left_eye, blink ? 3 : 10);
        lv_obj_set_height(pet->right_eye, blink ? 3 : 10);
    }

    const lv_coord_t bob = (pet->happy_ticks > 0)
        ? (lv_coord_t)((pet->ticks % 6U) < 3U ? -3 : 1)
        : (lv_coord_t)((pet->ticks % 20U) < 10U ? 0 : 1);
    lv_obj_set_y(pet->head, 5 + bob);
    lv_obj_set_y(pet->left_ear, 0 + bob);
    lv_obj_set_y(pet->right_ear, 0 + bob);
    lv_obj_set_y(pet->body, 59 + bob / 2);

    if (pet->happy_ticks > 0) {
        lv_obj_set_size(pet->mouth, 16, 6);
        lv_obj_set_x(pet->mouth, 31);
        lv_obj_set_style_bg_color(pet->mouth, lv_color_hex(0xA83D46), 0);
        if (pet->mood) lv_obj_clear_flag(pet->mood, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_set_size(pet->mouth, 9, 4);
        lv_obj_set_x(pet->mouth, 34);
        lv_obj_set_style_bg_color(pet->mouth, lv_color_hex(0x593C35), 0);
        if (pet->mood) lv_obj_add_flag(pet->mood, LV_OBJ_FLAG_HIDDEN);
    }
}

void kairo_pet_create(lv_obj_t *parent)
{
    if (!parent) return;

    s_pet = (kairo_pet_t){0};
    s_pet.root = lv_obj_create(parent);
    lv_obj_remove_style_all(s_pet.root);
    lv_obj_set_size(s_pet.root, 94, 132);
    lv_obj_set_pos(s_pet.root, 136, 150);
    lv_obj_clear_flag(s_pet.root, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *name = lv_label_create(s_pet.root);
    lv_label_set_text(name, "MILO");
    lv_obj_set_pos(name, 31, 111);
    lv_obj_set_style_text_color(name, lv_color_hex(0xA1A1AA), 0);

    s_pet.left_ear = shape(s_pet.root, 12, 0, 24, 30, 0xF3B45F, LV_RADIUS_CIRCLE);
    s_pet.right_ear = shape(s_pet.root, 58, 0, 24, 30, 0xF3B45F, LV_RADIUS_CIRCLE);
    s_pet.body = shape(s_pet.root, 17, 59, 60, 53, 0xEBA64F, LV_RADIUS_CIRCLE);
    s_pet.head = shape(s_pet.root, 8, 5, 78, 70, 0xF3B45F, LV_RADIUS_CIRCLE);

    /* Small inner ears, eyes, cheeks and mouth form the pet's face. */
    shape(s_pet.left_ear, 6, 5, 12, 17, 0xF49AA8, LV_RADIUS_CIRCLE);
    shape(s_pet.right_ear, 6, 5, 12, 17, 0xF49AA8, LV_RADIUS_CIRCLE);
    s_pet.left_eye = shape(s_pet.head, 21, 29, 7, 10, 0x352B2A, LV_RADIUS_CIRCLE);
    s_pet.right_eye = shape(s_pet.head, 50, 29, 7, 10, 0x352B2A, LV_RADIUS_CIRCLE);
    s_pet.left_cheek = shape(s_pet.head, 8, 43, 12, 7, 0xE98C91, LV_RADIUS_CIRCLE);
    s_pet.right_cheek = shape(s_pet.head, 58, 43, 12, 7, 0xE98C91, LV_RADIUS_CIRCLE);
    s_pet.mouth = shape(s_pet.head, 34, 47, 9, 4, 0x593C35, LV_RADIUS_CIRCLE);

    s_pet.mood = lv_label_create(s_pet.root);
    lv_label_set_text(s_pet.mood, "YAY!");
    lv_obj_set_pos(s_pet.mood, 34, 84);
    lv_obj_set_style_text_color(s_pet.mood, lv_color_hex(0xF9A8D4), 0);
    lv_obj_add_flag(s_pet.mood, LV_OBJ_FLAG_HIDDEN);

    lv_obj_add_flag(s_pet.head, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(s_pet.body, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(s_pet.head, pet_touch_cb, LV_EVENT_CLICKED, &s_pet);
    lv_obj_add_event_cb(s_pet.body, pet_touch_cb, LV_EVENT_CLICKED, &s_pet);

    lv_timer_create(pet_tick_cb, 120, &s_pet);
}
