#pragma once

/* The DeSmack model: a causal neural network that finds lip smacks and mouth clicks in speech.
 * Shipped as a prebuilt library under its own licence, see LICENSE next to this file.
 *
 * It runs once per hop of an STFT at 44.1 kHz with a 512-sample root-Hann window and a hop of 128. Every hop takes the
 * power in 32 ERB-spaced bands, and answers for the hop DESMACK_MODEL_LOOKAHEAD hops earlier.
 * Only create and destroy allocate; reset and run are safe on the audio thread. */

#ifdef __cplusplus
extern "C" {
#endif

#define DESMACK_MODEL_BANDS 32
#define DESMACK_MODEL_LOOKAHEAD 8

typedef struct DesmackModel DesmackModel;

DesmackModel* desmack_model_create(void);
void desmack_model_destroy(DesmackModel* model);
void desmack_model_reset(DesmackModel* model);

/* power: mean power per band.  gain: 0..1 per band.  click: probability that the hop is a smack, 0..1. */
void desmack_model_run(DesmackModel* model, const float* power, float* gain, float* click);

#ifdef __cplusplus
}
#endif
