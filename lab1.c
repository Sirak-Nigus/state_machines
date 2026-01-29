#include <stdio.h>
#include "pico/stdlib.h"
#include "pico/util/queue.h"
#include "hardware/pwm.h"
#include "hardware/gpio.h"

/* Forward declaration */
void button_isr(uint gpio, uint32_t events);

/* !!! PART 2 & 3 !!! */

/* !!! MIGHT WANT TO CHANGE THIS !!! */
#define BUTTON_DEBOUNCE_DELAY 00
#define QUEUE_SIZE 8
queue_t event_queue;

uint32_t last_press_time[3] = {0, 0, 0};
#define debounce_ms 50

#define NUM_STATES 4
#define NUM_EVENTS 4
/* !!! PART 1 !!! */
/* Light rope LEDs (GP0-GP3) */
#define LED_0_PIN 0
#define LED_1_PIN 1
#define LED_2_PIN 2
#define LED_3_PIN 3

#define b1_PIN 20
#define b2_PIN 21
#define b3_PIN 22

// For S3 fading
static int fade_value = 255;    // current brightness (0–255)
static int fade_direction = -1; // 1 = increasing, -1 = decreasing

/* Function pointer primitive */
typedef void (*state_func_t)(void);

typedef struct _state_t
{
    uint8_t id;
    state_func_t Enter;
    state_func_t Do;
    state_func_t Exit;
    uint32_t delay_ms;
} state_t;

typedef enum _event_t
{
    b1_evt = 0,
    b2_evt = 1,
    b3_evt = 2,
    no_evt = 3
} event_t;

/* !!! PART 2 & 3 !!! */
/* Define event queue */

void private_init()
{
    /* !!! PART 2 !!! */
    /* Event queue setup */
    queue_init(&event_queue, sizeof(event_t), QUEUE_SIZE);

    /* !!! PART 2 !!! */
    /* Button setup */
    gpio_init(b1_PIN);
    gpio_set_dir(b1_PIN, GPIO_IN);
    gpio_pull_up(b1_PIN);
    gpio_set_irq_enabled_with_callback(b1_PIN, GPIO_IRQ_EDGE_FALL, true, &button_isr);

    gpio_init(b2_PIN);
    gpio_set_dir(b2_PIN, GPIO_IN);
    gpio_pull_up(b2_PIN);
    gpio_set_irq_enabled_with_callback(b2_PIN, GPIO_IRQ_EDGE_FALL, true, &button_isr);

    gpio_init(b3_PIN);
    gpio_set_dir(b3_PIN, GPIO_IN);
    gpio_pull_up(b3_PIN);
    gpio_set_irq_enabled_with_callback(b3_PIN, GPIO_IRQ_EDGE_FALL, true, &button_isr);

    /* !!! PART 1 !!! */
    /* LED setup */
    gpio_init(LED_0_PIN);
    gpio_set_dir(LED_0_PIN, GPIO_OUT);
    gpio_put(LED_0_PIN, 0);

    gpio_init(LED_1_PIN);
    gpio_set_dir(LED_1_PIN, GPIO_OUT);
    gpio_put(LED_1_PIN, 0);

    gpio_init(LED_2_PIN);
    gpio_set_dir(LED_2_PIN, GPIO_OUT);
    gpio_put(LED_2_PIN, 0);

    gpio_init(LED_3_PIN);
    gpio_set_dir(LED_3_PIN, GPIO_OUT);
    gpio_put(LED_3_PIN, 0);

    // Configure PWM on LED0 (GP0)
    uint slice_num = pwm_gpio_to_slice_num(LED_0_PIN); // get PWM slice for LED0
    pwm_set_wrap(slice_num, 255);                      // 8-bit resolution
    pwm_set_gpio_level(LED_0_PIN, 0);                  // start off
    pwm_set_enabled(slice_num, true);                  // enable PWM
}

void button_isr(uint gpio, uint32_t events)
{

    /* !!! PART 2 !!! */
    event_t evt;
    uint32_t current_time = to_ms_since_boot(get_absolute_time());

    if (gpio == b1_PIN)
    {
        if (current_time - last_press_time[0] < debounce_ms)
            return;
        last_press_time[0] = current_time;
        evt = b1_evt;
    }
    else if (gpio == b2_PIN)
    {
        if (current_time - last_press_time[1] < debounce_ms)
            return;
        last_press_time[1] = current_time;
        evt = b2_evt;
    }
    else if (gpio == b3_PIN)
    {
        if (current_time - last_press_time[2] < debounce_ms)
            return;
        last_press_time[2] = current_time;
        evt = b3_evt;
        printf("Button 3 pressed\n");
    }
    else
        return;
    queue_try_add(&event_queue, &evt);
}

/* The next three methods are for convenience, you might want to use them. */
event_t get_event(void)
{
    /* !!!! PART 2 !!!! */
    event_t evt;
    if (queue_try_remove(&event_queue, &evt))
    {
        return evt;
    }
    return (event_t)no_evt;
}

void leds_off()
{
    /* !!! PART 1 !!! */
    gpio_put(LED_0_PIN, 0);
    gpio_put(LED_1_PIN, 0);
    gpio_put(LED_2_PIN, 0);
    gpio_put(LED_3_PIN, 0);
}

void leds_on()
{
    /* !!! PART 1 !!! */
    gpio_put(LED_0_PIN, 1);
    gpio_put(LED_1_PIN, 1);
    gpio_put(LED_2_PIN, 1);
    gpio_put(LED_3_PIN, 1);
}
void enter_state_3(void)
{
    // Turn off LEDs 1, 2, 3 (LED0 is controlled by PWM)
    gpio_put(LED_1_PIN, 0);
    gpio_put(LED_2_PIN, 0);
    gpio_put(LED_3_PIN, 0);
    // Switch LED0 to PWM mode
    gpio_set_function(LED_0_PIN, GPIO_FUNC_PWM);
    // Reset fade value
    fade_value = 255;
    fade_direction = -1;
    pwm_set_gpio_level(LED_0_PIN, fade_value);
}

void exit_state_3(void)
{
    // Switch LED0 back to GPIO mode
    gpio_set_function(LED_0_PIN, GPIO_FUNC_SIO);
    gpio_put(LED_0_PIN, 0);
}
/* !!! PART 1 !!! */
/* S0: Light rope pattern (left to right) on LEDs GP0-GP3 */
static uint8_t rope_position = 0;

void do_state_0(void)
{
    /* Turn off all LEDs */
    leds_off();
    /* Light up the current position */
    uint8_t led_pins[4] = {LED_0_PIN, LED_1_PIN, LED_2_PIN, LED_3_PIN};
    gpio_put(led_pins[rope_position], 1);
    /* Update position for next iteration */
    rope_position = (rope_position + 1) % 4;
}

void do_state_1(void)
{
    /* Blink all LEDs at the same time */
    static uint8_t blink_state = 0;
    if (blink_state)
    {
        leds_on();
        blink_state = 0;
    }
    else
    {
        leds_off();
        blink_state = 1;
    }
}
void do_state_2(void)
{
    /* Turn off all LEDs */
    leds_off();
    /* Light up the current position */
    uint8_t led_pins[4] = {LED_3_PIN, LED_2_PIN, LED_1_PIN, LED_0_PIN};
    gpio_put(led_pins[rope_position], 1);
    /* Update position for next iteration */
    rope_position = (rope_position + 1) % 4;
}

void do_state_3(void)
{
    // Update LED0 brightness via PWM
    pwm_set_gpio_level(LED_0_PIN, fade_value);

    // Change brightness
    fade_value += fade_direction * 5; // step size controls speed
    if (fade_value >= 255)
    {
        fade_value = 255;
        fade_direction = -1;
    }
    else if (fade_value <= 0)
    {
        fade_value = 0;
        fade_direction = 1;
    }
}
/* !!! PART 1 !!! */
const state_t state0 = {
    0,
    NULL,
    do_state_0,
    NULL,
    500};

/* !!! PART 2 !!! */
const state_t state1 = {
    1,
    NULL,
    do_state_1,
    NULL,
    500};

/* !!! PART 2 !!! */
const state_t state2 = {
    2,
    NULL,
    do_state_2,
    NULL,
    250};
const state_t state3 = {
    3,
    enter_state_3,
    do_state_3,
    exit_state_3,
    20};

/* !!! PART 2 !!! */
/* State transition table
   Rows: current state (0, 1, 2)
   Columns: event (b1_evt, b2_evt, b3_evt, no_evt)
   Table contains: next state pointer */
const state_t *state_table[NUM_STATES][NUM_EVENTS] = {
    /* State 0 */
    {
        &state2,
        &state1,
        &state3,
        &state0,
    },
    /* State 1 */
    {
        &state0,
        &state2,
        &state3,
        &state1,
    },
    /* State 2 */
    {
        &state1,
        &state0,
        &state3,
        &state2,
    },
    /* S3 */
    {&state0, &state0, &state0, &state0}};

/* !!! ALL PARTS !!! */
int main()
{
    stdio_init_all();
    private_init();

    const state_t *current_state = &state0; // pointer to current state
    event_t evt;

    for (;;)
    {
        // Call Enter() if defined
        if (current_state->Enter != NULL)
            current_state->Enter();

        while (1)
        {
            // Execute Do() function
            if (current_state->Do != NULL)
                current_state->Do();

            // Delay
            sleep_ms(current_state->delay_ms);

            // Check for events
            evt = get_event();

            if (evt != no_evt)
            {
                // Update current_state according to state table
                const state_t *prev_state = current_state;
                current_state = state_table[current_state->id][evt];

                // Exit inner loop to call Enter() of new state
                if (prev_state->Exit != NULL)
                    prev_state->Exit();

                break;
            }
        }
    }
}
