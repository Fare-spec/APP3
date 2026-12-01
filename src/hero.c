#include "client.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#define MAX_MESSAGE 128
#define REPLY_SIZE (MAXREP + 1)

static const size_t CHEMIN_GAGNE[][2] = {
    {0, 2}, {1, 2}, {1, 2}, {0, 2}, {0, 2}, {1, 2}, {1, 2}, {0, 2}, {1, 2}, {0, 2},
    {0, 2}, {1, 2}, {0, 2}, {0, 1}, {0, 1}, {1, 2}, {1, 2}, {1, 2}, {0, 1}, {1, 2},
    {0, 1}, {0, 1}, {0, 2}, {2, 3}, {2, 3}, {0, 3}, {2, 3}, {2, 3}, {1, 3}, {2, 3},
    {0, 3}, {2, 3}, {0, 3}, {0, 2}, {3, 5}, {0, 1}, {1, 2}, {3, 4}, {4, 5}, {1, 5},
    {1, 2}, {0, 2}, {3, 5}, {0, 4}, {0, 18}, {0, 1}, {0, 21}, {0, 1}, {0, 22}, {0, 1},
    {0, 9}, {0, 1}, {0, 6}, {0, 1}, {0, 4}, {0, 1}, {0, 10}, {0, 1}, {0, 14}, {0, 1},
    {0, 4}, {0, 1}, {0, 4}, {0, 1}, {0, 6}, {0, 1}, {0, 5}, {0, 1}, {1, 24}, {1, 2},
    {0, 5}, {0, 1}, {0, 1}, {3, 5}, {2, 5}, {0, 1}, {2, 5}, {4, 5}, {1, 2}, {0, 1},
    {79, 144}, {109, 145}};
#define CHEMIN_GAGNE_LEN (sizeof CHEMIN_GAGNE / sizeof CHEMIN_GAGNE[0])

static char reponse[REPLY_SIZE];

static void die(const char *message) {
    fprintf(stderr, "hero: %s\n", message);
    exit(1);
}

static void *xmalloc(size_t size) {
    void *memory = malloc(size);
    if (memory == NULL) die("out of memory");
    return memory;
}

static char *xstrndup(const char *text, size_t length) {
    char *copy = xmalloc(length + 1);
    memcpy(copy, text, length);
    copy[length] = '\0';
    return copy;
}

static char *xstrdup(const char *text) {
    return xstrndup(text, strlen(text));
}

static void say(const char *message) {
    if (strlen(message) + 4 > MAX_MESSAGE) die("message too long");
    char buffer[MAX_MESSAGE];
    strcpy(buffer, message);
    if (envoyer_recevoir(buffer, reponse) < 0) die("connection lost");
}

static void login(const char *credentials) {
    connexion((char *)getenv("APPOLAB_HOST"));
    const char *line = credentials;
    while (*line != '\0') {
        const char *newline = strchr(line, '\n');
        size_t length = newline ? (size_t)(newline - line) + 1 : strlen(line);
        char *text = xstrndup(line, length);
        say(text);
        free(text);
        line += length;
    }
    say("load hero");
}

static char *leading_id(const char *text) {
    size_t length = 0;
    while (isalnum((unsigned char)text[length])) length++;
    return xstrndup(text, length);
}

static size_t parse_options(const char *text, char ***out) {
    static const char CHOICE[] = "entre la page ";
    static const char NEXT[] = "la page ";
    static const char MARKERS[][40] = {"continue en page ", "continue en allant à la page "};

    char **ids = NULL;
    size_t count = 0, cap = 0;
    const char *choice = strstr(text, CHOICE);
    if (choice != NULL) {
        choice += strlen(CHOICE);
        const char *dot = strchr(choice, '.');
        size_t length = dot ? (size_t)(dot - choice) : strlen(choice);
        char *list = xstrndup(choice, length);
        char *cursor = list;
        for (;;) {
            char *id = leading_id(cursor);
            if (id[0] != '\0') {
                if (count == cap) {
                    cap = cap ? 2 * cap : 4;
                    ids = realloc(ids, cap * sizeof *ids);
                    if (ids == NULL) die("out of memory");
                }
                ids[count++] = id;
            } else {
                free(id);
            }
            char *next = strstr(cursor, NEXT);
            if (next == NULL) break;
            cursor = next + strlen(NEXT);
        }
        free(list);
        if (count > 0) {
            *out = ids;
            return count;
        }
    }
    for (size_t m = 0; m < sizeof MARKERS / sizeof MARKERS[0]; m++) {
        const char *found = strstr(text, MARKERS[m]);
        if (found == NULL) continue;
        char *id = leading_id(found + strlen(MARKERS[m]));
        if (id[0] != '\0') {
            ids = xmalloc(sizeof *ids);
            ids[0] = id;
            *out = ids;
            return 1;
        }
        free(id);
    }
    *out = NULL;
    return 0;
}

static void free_strings(char **items, size_t count) {
    for (size_t i = 0; i < count; i++) free(items[i]);
    free(items);
}

static void print_oneline(FILE *out, const char *text) {
    for (; *text != '\0'; text++) fputc(*text == '\n' ? ' ' : *text, out);
}

static char *read_credentials(void) {
    FILE *file = fopen(".env", "r");
    if (file == NULL) die("cannot read .env");
    size_t length = 0, cap = 256;
    char *contents = xmalloc(cap);
    int c;
    while ((c = fgetc(file)) != EOF) {
        if (length + 1 == cap) {
            cap *= 2;
            contents = realloc(contents, cap);
            if (contents == NULL) die("out of memory");
        }
        contents[length++] = (char)c;
    }
    fclose(file);
    contents[length] = '\0';
    int blank = 1;
    for (size_t i = 0; i < length; i++) {
        if (!isspace((unsigned char)contents[i])) blank = 0;
    }
    if (blank) die(".env is empty");
    return contents;
}

static void win_route(const char *credentials) {
    login(credentials);
    say("start");
    if (strstr(reponse, "choisissez un nom") != NULL) say("spectre");
    char *text = xstrdup(reponse);
    for (size_t step = 0; step < CHEMIN_GAGNE_LEN; step++) {
        char **options;
        size_t count = parse_options(text, &options);
        size_t position = CHEMIN_GAGNE[step][0];
        size_t expected = CHEMIN_GAGNE[step][1];
        if (count != expected || position >= count) {
            printf("route differs at step %zu: %zu options instead of %zu: ", step + 1, count, expected);
            print_oneline(stdout, text);
            printf("\n");
            free(text);
            free_strings(options, count);
            return;
        }
        say(options[position]);
        free(text);
        free_strings(options, count);
        text = xstrdup(reponse);
    }
    printf("final page: ");
    print_oneline(stdout, text);
    printf("\n");
    free(text);
    say("perlimpimpin");
    printf("reply to perlimpimpin: ");
    print_oneline(stdout, reponse);
    printf("\n");
}

int main(void) {
    char *credentials = read_credentials();
    win_route(credentials);
    free(credentials);
    deconnexion();
    return 0;
}
