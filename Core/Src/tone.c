#include "main.h"
#include <math.h>
#include "tone.h"
#include "queue.h"

// Expand the buffer to 64 as required by Lab 10 section 4.3
#define NUM_STEPS 64
#define QUEUE_SIZE 64

#define DAC_MASK 4095 // 4095 is max 12-bit DAC value
#define PI 3.1415927

// Tell this file that the DAC handle exists over in main.c
extern DAC_HandleTypeDef hdac;

int sine_table[NUM_STEPS];
Queue play_queue;

void timer_callback_isr(void);
void sinewave_init(void);

void tone_init(void) {
	queue_init(&play_queue, QUEUE_SIZE);
	sinewave_init();
}

void tone_play_with_busy_waiting(int period_us, int num_cycles, wavetype wave) {
	int sample;
	int step;
	while(num_cycles-- > 0) {
		for (step = 0; step < NUM_STEPS; step++) {
			switch(wave) {
				case SINE:
					sample = sine_table[step];
					break;
				case SQUARE:
					sample = step < NUM_STEPS / 2 ? 0 : DAC_MASK;
					break;
				case RAMP:
					sample = (step * DAC_MASK) / NUM_STEPS;
					break;
			}
			// Wait until SW1 (PC0) is released
			while (HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_0) == GPIO_PIN_RESET) ;

			// Use HAL to set DAC value
			HAL_DAC_SetValue(&hdac, DAC_CHANNEL_1, DAC_ALIGN_12B_R, sample);
			HAL_Delay(period_us / 1000);
		}
	}
}

void tone_play_with_interrupt(int period_us, int num_cycles, wavetype wave) {
	int sample;
	int step;

	while(num_cycles-- > 0) {
		for (step = 0; step < NUM_STEPS; step++) {

            // Toggle PERIOD (PA3) at the start of every new full wave cycle
			if (step == 0) {
				HAL_GPIO_TogglePin(GPIOA, GPIO_PIN_3);
			}

			switch(wave) {
				case SINE:
					sample = sine_table[step];
					break;
				case SQUARE:
					sample = step < NUM_STEPS / 2 ? 0 : DAC_MASK;
					break;
				case RAMP:
					sample = (step * DAC_MASK) / NUM_STEPS;
					break;
			}

			// Wait while switch SW1 (PC0) is pressed (assuming Pull-Up, 0 = pressed)
			while (HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_0) == GPIO_PIN_RESET) ;

			// Keep trying to enqueue. If it fails (queue is full), turn on Green LED (PA5)!
			while (!queue_enqueue(&play_queue, sample)) {
				HAL_GPIO_WritePin(Green_GPIO_Port, Green_Pin, GPIO_PIN_SET);   // Green ON
				HAL_GPIO_WritePin(Red_GPIO_Port, Red_Pin, GPIO_PIN_RESET);     // Red OFF
				HAL_GPIO_WritePin(Blue_GPIO_Port, Blue_Pin, GPIO_PIN_RESET);   // Blue OFF
			}
	    }
    }
}

void timer_callback_isr(void) {
	int sample;

	// Toggle SAMPLE pin (PA2) every single time the ISR fires
	HAL_GPIO_TogglePin(GPIOA, GPIO_PIN_2);

	if (queue_dequeue(&play_queue, &sample)) {
		    // SUCCESS: We got a sample!
		    HAL_DAC_SetValue(&hdac, DAC_CHANNEL_1, DAC_ALIGN_12B_R, sample);

		    // Turn Blue LED ON, others OFF
		    HAL_GPIO_WritePin(Blue_GPIO_Port, Blue_Pin, GPIO_PIN_SET);
		    HAL_GPIO_WritePin(Red_GPIO_Port, Red_Pin, GPIO_PIN_RESET);
	        HAL_GPIO_WritePin(Green_GPIO_Port, Green_Pin, GPIO_PIN_RESET);
		} else {
		    // UNDERFLOW: Queue is empty, ISR starved!
		    // Turn Red LED ON, others OFF
		    HAL_GPIO_WritePin(Red_GPIO_Port, Red_Pin, GPIO_PIN_SET);
		    HAL_GPIO_WritePin(Green_GPIO_Port, Green_Pin, GPIO_PIN_RESET);
	        HAL_GPIO_WritePin(Blue_GPIO_Port, Blue_Pin, GPIO_PIN_RESET);
		}
}

void sinewave_init(void) {
	int n;
	for (n = 0; n < NUM_STEPS; n++) {
		sine_table[n] = (int)((DAC_MASK) * (1 + sin(n * 2 * PI / NUM_STEPS)) / 2);
	}
}
