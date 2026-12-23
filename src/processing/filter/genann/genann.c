/*
 * GENANN - Minimal C Artificial Neural Network
 *
 * Copyright (c) 2015, 2016 Lewis Van Winkle
 *
 * http://CodePlea.com
 *
 * This software is provided 'as-is', without any express or implied
 * warranty. In no event will the authors be held liable for any damages
 * arising from the use of this software.
 *
 * Permission is granted to anyone to use this software for any purpose,
 * including commercial applications, and to alter it and redistribute it
 * freely, subject to the following restrictions:
 *
 * 1. The origin of this software must not be misrepresented; you must not
 *    claim that you wrote the original software. If you use this software
 *    in a product, an acknowledgement in the product documentation would be
 *    appreciated but is not required.
 * 2. Altered source versions must be plainly marked as such, and must not be
 *    misrepresented as being the original software.
 * 3. This notice may not be removed or altered from any source distribution.
 *
 */

#include "genann.h"

#include <assert.h>
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <stdint.h>
#include <pthread.h>

#if defined(__linux) || defined(__APPLE__)
#include <locale.h>
#endif

#define LOOKUP_SIZE 4096

static double genann_sigmoid_interval;
static double genann_sigmoid_lookup[LOOKUP_SIZE];
static pthread_once_t genann_sigmoid_once = PTHREAD_ONCE_INIT;

double genann_act_sigmoid(double a) {
    if (a < -45.0) return 0.0;
    if (a > 45.0) return 1.0;
    return 1.0 / (1.0 + exp(-a));
}

static void genann_initialize_sigmoid_lookup(void)
{
    const double min = -15.0;
    const double max = 15.0;
    genann_sigmoid_interval = (max - min) / LOOKUP_SIZE;
    for (int i = 0; i < LOOKUP_SIZE; ++i)
        genann_sigmoid_lookup[i] = genann_act_sigmoid(min + genann_sigmoid_interval * i);
}


double genann_act_sigmoid_cached(double a) {
    /* If you're optimizing for memory usage, just
     * delete this entire function and replace references
     * of genann_act_sigmoid_cached to genann_act_sigmoid
     */
    if (pthread_once(&genann_sigmoid_once, genann_initialize_sigmoid_lookup) != 0)
        return genann_act_sigmoid(a);

    if (!(a == a))
        return a;
    if (a <= -15.0)
        return genann_sigmoid_lookup[0];
    if (a >= 15.0)
        return genann_sigmoid_lookup[LOOKUP_SIZE-1];

    int i;
    i = (int)((a + 15.0) / genann_sigmoid_interval + 0.5);
    if (i <= 0) return genann_sigmoid_lookup[0];
    if (i >= LOOKUP_SIZE) return genann_sigmoid_lookup[LOOKUP_SIZE-1];
    return genann_sigmoid_lookup[i];
}


double genann_act_threshold(double a) {
    return a > 0;
}


double genann_act_linear(double a) {
    return a;
}


genann *genann_init(int inputs, int hidden_layers, int hidden, int outputs) {
    if (hidden_layers < 0) return 0;
    if (inputs < 1) return 0;
    if (outputs < 1) return 0;
    if (hidden_layers > 0 && hidden < 1) return 0;


    if (inputs == INT_MAX || hidden == INT_MAX || outputs == INT_MAX || hidden_layers == INT_MAX)
        return 0;

    size_t hidden_weights = 0;
    if (hidden_layers) {
        if ((size_t)hidden > SIZE_MAX / ((size_t)inputs + 1))
            return 0;
        hidden_weights = ((size_t)inputs + 1) * (size_t)hidden;
        if (hidden_layers > 1) {
            size_t connector_count = (size_t)hidden_layers - 1;
            if (connector_count > SIZE_MAX / ((size_t)hidden + 1))
                return 0;
            connector_count *= (size_t)hidden + 1;
            if (connector_count > SIZE_MAX / (size_t)hidden)
                return 0;
            connector_count *= (size_t)hidden;
            if (hidden_weights > SIZE_MAX - connector_count)
                return 0;
            hidden_weights += connector_count;
        }
    }
    size_t output_count = (size_t)(hidden_layers ? hidden + 1 : inputs + 1);
    if ((size_t)outputs > SIZE_MAX / output_count)
        return 0;
    size_t output_weights = output_count * (size_t)outputs;
    if (hidden_weights > SIZE_MAX - output_weights)
        return 0;
    size_t total_weights = hidden_weights + output_weights;
    size_t hidden_neurons = 0;
    if (hidden_layers) {
        if ((size_t)hidden_layers > SIZE_MAX / (size_t)hidden)
            return 0;
        hidden_neurons = (size_t)hidden * (size_t)hidden_layers;
    }
    if ((size_t)inputs > SIZE_MAX - hidden_neurons)
        return 0;
    size_t total_neurons = (size_t)inputs + hidden_neurons;
    if ((size_t)outputs > SIZE_MAX - total_neurons)
        return 0;
    total_neurons += (size_t)outputs;
    if (total_weights > INT_MAX || total_neurons > INT_MAX ||
        total_neurons < (size_t)inputs)
        return 0;

    size_t payload = total_weights;
    if (total_neurons > SIZE_MAX - payload)
        return 0;
    payload += total_neurons;
    size_t delta_neurons = total_neurons - (size_t)inputs;
    if (delta_neurons > SIZE_MAX - payload)
        return 0;
    payload += delta_neurons;
    if (payload > (SIZE_MAX - sizeof(genann)) / sizeof(double))
        return 0;

    /* Allocate extra size for weights, outputs, and deltas. */
    const size_t size = sizeof(genann) + sizeof(double) * payload;
    genann *ret = malloc(size);
    if (!ret) return 0;

    ret->inputs = inputs;
    ret->hidden_layers = hidden_layers;
    ret->hidden = hidden;
    ret->outputs = outputs;

    ret->total_weights = (int)total_weights;
    ret->total_neurons = (int)total_neurons;

    /* Set pointers. */
    ret->weight = (double*)((char*)ret + sizeof(genann));
    ret->output = ret->weight + ret->total_weights;
    ret->delta = ret->output + ret->total_neurons;

    genann_randomize(ret);

    ret->activation_hidden = genann_act_sigmoid_cached;
    ret->activation_output = genann_act_sigmoid_cached;

    return ret;
}


genann *genann_read(char *in) {
    int inputs, hidden_layers, hidden, outputs;
    char *token;

    if (!in)
        return NULL;

    token = strtok(in, " \t\n");
    if (!token) return NULL;
    inputs = atoi(token);
    token = strtok(NULL, " \t\n");
    if (!token) return NULL;
    hidden_layers = atoi(token);
    token = strtok(NULL, " \t\n");
    if (!token) return NULL;
    hidden = atoi(token);
    token = strtok(NULL, " \t\n");
    if (!token) return NULL;
    outputs = atoi(token);

    genann *ann = genann_init(inputs, hidden_layers, hidden, outputs);
    if (!ann)
        return NULL;

#if defined(__linux) || defined(__APPLE__)
    setlocale( LC_NUMERIC, "C" );
#endif
    for (int i = 0; i < ann->total_weights; ++i)
    {
        token = strtok(NULL, " \t\n");
        if (!token) {
            genann_free(ann);
            return NULL;
        }
        ann->weight[i] = strtod(token, NULL);
    }

    return ann;
}


genann *genann_copy(genann const *ann) {
    if (!ann || ann->total_weights < 0 || ann->total_neurons < ann->inputs || ann->inputs < 0)
        return NULL;
    size_t payload = (size_t)ann->total_weights;
    if ((size_t)ann->total_neurons > SIZE_MAX - payload)
        return NULL;
    payload += (size_t)ann->total_neurons;
    size_t delta_neurons = (size_t)ann->total_neurons - (size_t)ann->inputs;
    if (delta_neurons > SIZE_MAX - payload)
        return NULL;
    payload += delta_neurons;
    if (payload > (SIZE_MAX - sizeof(genann)) / sizeof(double))
        return NULL;
    const size_t size = sizeof(genann) + sizeof(double) * payload;
    genann *ret = malloc(size);
    if (!ret) return 0;

    memcpy(ret, ann, size);

    /* Set pointers. */
    ret->weight = (double*)((char*)ret + sizeof(genann));
    ret->output = ret->weight + ret->total_weights;
    ret->delta = ret->output + ret->total_neurons;

    return ret;
}


void genann_randomize(genann *ann) {
    if (!ann)
        return;
    int i;
    for (i = 0; i < ann->total_weights; ++i) {
        double r = GENANN_RANDOM();
        /* Sets weights from -0.5 to 0.5. */
        ann->weight[i] = r - 0.5;
    }
}


void genann_free(genann *ann) {
    /* The weight, output, and delta pointers go to the same buffer. */
    free(ann);
}


double const *genann_run(genann const *ann, double const *inputs) {
    if (!ann || !inputs)
        return NULL;
    double const *w = ann->weight;
    double *o = ann->output + ann->inputs;
    double const *i = ann->output;

    /* Copy the inputs to the scratch area, where we also store each neuron's
     * output, for consistency. This way the first layer isn't a special case. */
    memcpy(ann->output, inputs, sizeof(double) * ann->inputs);

    int h, j, k;

    const genann_actfun act = ann->activation_hidden;
    const genann_actfun acto = ann->activation_output;

    /* Figure hidden layers, if any. */
    for (h = 0; h < ann->hidden_layers; ++h) {
        for (j = 0; j < ann->hidden; ++j) {
            double sum = *w++ * -1.0;
            for (k = 0; k < (h == 0 ? ann->inputs : ann->hidden); ++k) {
                sum += *w++ * i[k];
            }
            *o++ = act(sum);
        }


        i += (h == 0 ? ann->inputs : ann->hidden);
    }

    double const *ret = o;

    /* Figure output layer. */
    for (j = 0; j < ann->outputs; ++j) {
        double sum = *w++ * -1.0;
        for (k = 0; k < (ann->hidden_layers ? ann->hidden : ann->inputs); ++k) {
            sum += *w++ * i[k];
        }
        *o++ = acto(sum);
    }

    /* Sanity check that we used all weights and wrote all outputs. */
    assert(w - ann->weight == ann->total_weights);
    assert(o - ann->output == ann->total_neurons);

    return ret;
}


void genann_train(genann const *ann, double const *inputs, double const *desired_outputs, double learning_rate) {
    if (!ann || !inputs || !desired_outputs)
        return;
    /* To begin with, we must run the network forward. */
    genann_run(ann, inputs);

    int h, j, k;

    /* First set the output layer deltas. */
    {
        double const *o = ann->output + ann->inputs + ann->hidden * ann->hidden_layers; /* First output. */
        double *d = ann->delta + ann->hidden * ann->hidden_layers; /* First delta. */
        double const *t = desired_outputs; /* First desired output. */


        /* Set output layer deltas. */
        if (ann->activation_output == genann_act_linear) {
            for (j = 0; j < ann->outputs; ++j) {
                *d++ = *t++ - *o++;
            }
        } else {
            for (j = 0; j < ann->outputs; ++j) {
                *d++ = (*t - *o) * *o * (1.0 - *o);
                ++o; ++t;
            }
        }
    }


    /* Set hidden layer deltas, start on last layer and work backwards. */
    /* Note that loop is skipped in the case of hidden_layers == 0. */
    for (h = ann->hidden_layers - 1; h >= 0; --h) {

        /* Find first output and delta in this layer. */
        double const *o = ann->output + ann->inputs + (h * ann->hidden);
        double *d = ann->delta + (h * ann->hidden);

        /* Find first delta in following layer (which may be hidden or output). */
        double const * const dd = ann->delta + ((h+1) * ann->hidden);

        /* Find first weight in following layer (which may be hidden or output). */
        double const * const ww = ann->weight + ((ann->inputs+1) * ann->hidden) + ((ann->hidden+1) * ann->hidden * (h));

        for (j = 0; j < ann->hidden; ++j) {

            double delta = 0;

            for (k = 0; k < (h == ann->hidden_layers-1 ? ann->outputs : ann->hidden); ++k) {
                const double forward_delta = dd[k];
                const int windex = k * (ann->hidden + 1) + (j + 1);
                const double forward_weight = ww[windex];
                delta += forward_delta * forward_weight;
            }

            *d = *o * (1.0-*o) * delta;
            ++d; ++o;
        }
    }


    /* Train the outputs. */
    {
        /* Find first output delta. */
        double const *d = ann->delta + ann->hidden * ann->hidden_layers; /* First output delta. */

        /* Find first weight to first output delta. */
        double *w = ann->weight + (ann->hidden_layers
                ? ((ann->inputs+1) * ann->hidden + (ann->hidden+1) * ann->hidden * (ann->hidden_layers-1))
                : (0));

        /* Find first output in previous layer. */
        double const * const i = ann->output + (ann->hidden_layers
                ? (ann->inputs + (ann->hidden) * (ann->hidden_layers-1))
                : 0);

        /* Set output layer weights. */
        for (j = 0; j < ann->outputs; ++j) {
            for (k = 0; k < (ann->hidden_layers ? ann->hidden : ann->inputs) + 1; ++k) {
                if (k == 0) {
                    *w++ += *d * learning_rate * -1.0;
                } else {
                    *w++ += *d * learning_rate * i[k-1];
                }
            }

            ++d;
        }

        assert(w - ann->weight == ann->total_weights);
    }


    /* Train the hidden layers. */
    for (h = ann->hidden_layers - 1; h >= 0; --h) {

        /* Find first delta in this layer. */
        double const *d = ann->delta + (h * ann->hidden);

        /* Find first input to this layer. */
        double const *i = ann->output + (h
                ? (ann->inputs + ann->hidden * (h-1))
                : 0);

        /* Find first weight to this layer. */
        double *w = ann->weight + (h
                ? ((ann->inputs+1) * ann->hidden + (ann->hidden+1) * (ann->hidden) * (h-1))
                : 0);


        for (j = 0; j < ann->hidden; ++j) {
            for (k = 0; k < (h == 0 ? ann->inputs : ann->hidden) + 1; ++k) {
                if (k == 0) {
                    *w++ += *d * learning_rate * -1.0;
                } else {
                    *w++ += *d * learning_rate * i[k-1];
                }
            }
            ++d;
        }

    }

}


void genann_write(genann const *ann, FILE *out) {
    if (!ann || !out)
        return;
    fprintf(out, "%d %d %d %d", ann->inputs, ann->hidden_layers, ann->hidden, ann->outputs);

    int i;
    for (i = 0; i < ann->total_weights; ++i) {
        fprintf(out, " %.20e", ann->weight[i]);
    }
}


