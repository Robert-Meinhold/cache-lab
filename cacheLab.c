#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <getopt.h>
#include "cachelab.h"

typedef struct {
    int valid;
    unsigned long long tag;
    int lastUsed;
    int added;
} CacheLine;

typedef struct {
    unsigned long long value;
    char text[64];
} Address;

void printResult(int hits, int misses, int missRate, int runTime) {
    printf("[result] hits: %d misses: %d miss rate: %d%% total running time: %d cycle\n",
           hits, misses, missRate, runTime);
}

int getSet(unsigned long long address, int s, int b) {
    return (int)((address >> b) & ((1ULL << s) - 1));
}

unsigned long long getTag(unsigned long long address, int s, int b) {
    return address >> (s + b);
}

int chooseLine(CacheLine lines[], int lineCount, char *rule,
               Address addresses[], int current, int total, int s, int b) {
    int chosen = 0;

    if (strcmp(rule, "optimal") == 0) {
        int farthest = -1;
        int set = getSet(addresses[current].value, s, b);

        for (int j = 0; j < lineCount; j++) {
            int next = total;
            for (int k = current + 1; k < total; k++) {
                if (getSet(addresses[k].value, s, b) == set &&
                    getTag(addresses[k].value, s, b) == lines[j].tag) {
                    next = k;
                    break;
                }
            }
            if (next > farthest) {
                farthest = next;
                chosen = j;
            }
        }
    } else {
        int oldest = lines[0].lastUsed;
        if (strcmp(rule, "fifo") == 0) {
            oldest = lines[0].added;
        }

        for (int j = 1; j < lineCount; j++) {
            int time = lines[j].lastUsed;
            if (strcmp(rule, "fifo") == 0) {
                time = lines[j].added;
            }
            if (time < oldest) {
                oldest = time;
                chosen = j;
            }
        }
    }
    return chosen;
}

int main(int argc, char *argv[]) {
    int m = -1, s = -1, e = -1, b = -1;
    char *fileName = NULL;
    char *rule = NULL;
    int option;

    while ((option = getopt(argc, argv, "m:s:e:b:i:r:")) != -1) {
        switch (option) {
            case 'm': m = atoi(optarg); break;
            case 's': s = atoi(optarg); break;
            case 'e': e = atoi(optarg); break;
            case 'b': b = atoi(optarg); break;
            case 'i': fileName = optarg; break;
            case 'r': rule = optarg; break;
            default:
                printf("Invalid option\n");
                return 1;
        }
    }

    if (m < 1 || m > 64 || s < 0 || e < 0 || b < 0 ||
        s >= 31 || e >= 31 || b >= 64 || s + b >= m ||
        fileName == NULL || rule == NULL) {
        printf("Missing or invalid option\n");
        return 1;
    }
    if (strcmp(rule, "lru") != 0 && strcmp(rule, "fifo") != 0 &&
        strcmp(rule, "optimal") != 0) {
        printf("Invalid replacement algorithm\n");
        return 1;
    }

    FILE *file = fopen(fileName, "r");
    if (file == NULL) {
        printf("Could not open file\n");
        return 1;
    }

    int total = 0;
    char word[64];
    while (fscanf(file, "%63s", word) == 1) {
        total++;
    }
    rewind(file);

    Address *addresses = malloc((total + 1) * sizeof(Address));
    if (addresses == NULL) {
        fclose(file);
        return 1;
    }
    for (int i = 0; i < total; i++) {
        fscanf(file, "%63s", addresses[i].text);
        addresses[i].value = strtoull(addresses[i].text, NULL, 16);
    }
    fclose(file);

    int setCount = 1 << s;
    int lineCount = 1 << e;
    CacheLine **cache = malloc((size_t)setCount * sizeof(CacheLine *));
    if (cache == NULL) {
        free(addresses);
        return 1;
    }
    for (int i = 0; i < setCount; i++) {
        cache[i] = calloc(lineCount, sizeof(CacheLine));
        if (cache[i] == NULL) {
            for (int j = 0; j < i; j++) {
                free(cache[j]);
            }
            free(cache);
            free(addresses);
            return 1;
        }
    }

    int hits = 0;
    int misses = 0;

    for (int i = 0; i < total; i++) {
        int set = getSet(addresses[i].value, s, b);
        unsigned long long tag = getTag(addresses[i].value, s, b);
        int found = -1;
        int empty = -1;

        for (int j = 0; j < lineCount; j++) {
            if (cache[set][j].valid == 1 && cache[set][j].tag == tag) {
                found = j;
                break;
            }
            if (cache[set][j].valid == 0 && empty == -1) {
                empty = j;
            }
        }

        if (found != -1) {
            hits++;
            cache[set][found].lastUsed = i + 1;
            printf("%s H\n", addresses[i].text);
        } else {
            misses++;
            int place = empty;
            if (place == -1) {
                place = chooseLine(cache[set], lineCount, rule,
                                   addresses, i, total, s, b);
            }
            cache[set][place].valid = 1;
            cache[set][place].tag = tag;
            cache[set][place].lastUsed = i + 1;
            cache[set][place].added = i + 1;
            printf("%s M\n", addresses[i].text);
        }
    }

    int missRate = 0;
    if (total > 0) {
        missRate = misses * 100 / total;
    }
    int runTime = total * HIT_TIME + misses * MISS_PENALTY;
    printResult(hits, misses, missRate, runTime);

    for (int i = 0; i < setCount; i++) {
        free(cache[i]);
    }
    free(cache);
    free(addresses);
    return 0;
}
