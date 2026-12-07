#include "carrier_performance.h"

#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

static void catalog(void)
{
    printf("{\n  \"version\": 1,\n  \"ranges\": [");
    for (unsigned i = 0; i < CARRIER_PARAMETERS; ++i) {
        CarrierRange r = carrier_ranges[i];
        printf("%s[%g,%g,%s]", i ? "," : "", r.low, r.high, r.integer ? "true" : "false");
    }
    puts("],\n  \"presets\": [");
    for (size_t i = 0; i < carrier_preset_count(); ++i) {
        const CarrierPreset *p = carrier_preset(i);
        printf("    {\"id\":\"%s\",\"name\":\"%s\",\"description\":\"%s\",\"voicings\":\"%s\",\"use\":\"%s\",\"parameters\":[",
            p->id, p->name, p->description, p->voicings, p->use);
        for (unsigned k = 0; k < CARRIER_PARAMETERS; ++k)
            printf("%s%g", k ? "," : "", p->value[k]);
        printf("]}%s\n", i + 1 < carrier_preset_count() ? "," : "");
    }
    puts("  ]\n}");
}

static bool number(const char *arg, uint32_t *out)
{
    char *end;
    errno = 0;
    uintmax_t n = strtoumax(arg, &end, 10);
    if (*arg < '0' || *arg > '9' || *end || errno || n > UINT32_MAX) return false;
    *out = (uint32_t)n;
    return true;
}

static int read_event(CarrierEvent *event)
{
    char line[160], extra;
    uint64_t frame;
    if (!fgets(line, sizeof line, stdin)) return ferror(stdin) ? -1 : 0;
    if (sscanf(line, "%" SCNu64 ",%d,%d,%d,%f %c", &frame, &event->type,
               &event->channel, &event->key, &event->value, &extra) != 5) return -1;
    event->frame = frame;
    return 1;
}

static bool render(unsigned rate, unsigned frames, unsigned preset, uint32_t seed)
{
    CarrierPerformance p;
    if (!carrier_performance_init(&p, (float)rate) || !carrier_synth_preset(&p.synth, preset)) return false;
    carrier_synth_seed(&p.synth, seed);
    carrier_synth_reset(&p.synth);
    CarrierEvent event;
    int status = read_event(&event);
    uint64_t previous = 0;
    float buffer[128];
    for (uint64_t clock = 0; clock < frames;) {
        unsigned length = frames - clock < 128 ? (unsigned)(frames - clock) : 128;
        while (status > 0 && event.frame < clock + length) {
            if (event.frame < clock || event.frame < previous ||
                !carrier_performance_enqueue(&p, (unsigned)(event.frame - clock),
                    event.type, event.channel, event.key, event.value)) return false;
            previous = event.frame;
            status = read_event(&event);
        }
        if (status < 0) return false;
        carrier_performance_process(&p, buffer, length);
        if (fwrite(buffer, sizeof buffer[0], length, stdout) != length) return false;
        clock += length;
    }
    return status == 0 && fflush(stdout) == 0;
}

int main(int argc, char **argv)
{
    if (argc == 2 && strcmp(argv[1], "catalog") == 0) {
        catalog();
        return 0;
    }
    uint32_t rate, frames, preset, seed;
#ifdef _WIN32
    if (_setmode(_fileno(stdout), _O_BINARY) == -1) return 1;
#endif
    if (argc == 5 && number(argv[1], &rate) && number(argv[2], &frames) && frames &&
        number(argv[3], &preset) && number(argv[4], &seed) && render(rate, frames, preset, seed))
        return 0;
    fputs("Usage: m3_synth RATE FRAMES PRESET_INDEX SEED < frame,type,channel,key,value CSV\n"
          "Events must be valid, sorted and within the render. Queue capacity is 128 per block.\n", stderr);
    return 1;
}
