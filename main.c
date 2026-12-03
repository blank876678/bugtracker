#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <unistd.h>

#define DATABASE "bugs.tsv"

typedef struct {
    long id;
    char status[12];
    char priority[8];
    char title[121];
    char description[1001];
} Bug;

static int valid_status(const char *value)
{
    return !strcmp(value, "open") || !strcmp(value, "in-progress") ||
           !strcmp(value, "closed");
}

static int valid_priority(const char *value)
{
    return !strcmp(value, "low") || !strcmp(value, "medium") ||
           !strcmp(value, "high");
}

static int valid_text(const char *value, size_t maximum)
{
    return *value && strlen(value) <= maximum && !strpbrk(value, "\t\r\n");
}

static long parse_id(const char *value)
{
    if (!*value || value[strspn(value, "0123456789")])
        return 0;

    errno = 0;
    long id = strtol(value, NULL, 10);
    return errno ? 0 : id;
}

static int load_bugs(Bug **bugs, size_t *count)
{
    FILE *file = fopen(DATABASE, "r");
    if (!file) {
        if (errno == ENOENT)
            return 1;
        perror(DATABASE);
        return 0;
    }

    char *line = NULL;
    size_t capacity = 0;
    ssize_t length;
    int ok = 1;
    while ((length = getline(&line, &capacity, file)) >= 0) {
        if (line[length - 1] != '\n' || memchr(line, '\0', (size_t)length)) {
            ok = 0;
            break;
        }
        line[length - 1] = '\0';
        char *fields[5] = {line};
        for (size_t i = 1; i < 5; ++i) {
            char *separator = strchr(fields[i - 1], '\t');
            if (!separator)
                break;
            *separator = '\0';
            fields[i] = separator + 1;
        }

        long id = parse_id(fields[0]);
        if (!fields[4] || !id || (*count && id <= (*bugs)[*count - 1].id) ||
            !valid_status(fields[1]) || !valid_priority(fields[2]) ||
            !valid_text(fields[3], 120) || !valid_text(fields[4], 1000)) {
            ok = 0;
            break;
        }

        Bug *next = realloc(*bugs, (*count + 1) * sizeof **bugs);
        if (!next) {
            perror("realloc");
            ok = 0;
            break;
        }
        *bugs = next;
        Bug *bug = &next[(*count)++];
        bug->id = id;
        strcpy(bug->status, fields[1]);
        strcpy(bug->priority, fields[2]);
        strcpy(bug->title, fields[3]);
        strcpy(bug->description, fields[4]);
    }

    if (ferror(file) || !feof(file))
        ok = 0;
    if (!ok)
        fprintf(stderr, "Could not load %s near record %zu.\n", DATABASE, *count + 1);
    free(line);
    fclose(file);
    return ok;
}

static int save_bugs(const Bug *bugs, size_t count)
{
    char temporary[] = "bugs.tsv.tmp.XXXXXX";
    int fd = mkstemp(temporary);
    if (fd < 0) {
        perror("Creating temporary database");
        return 0;
    }

    FILE *file = fdopen(fd, "w");
    int ok = file != NULL;
    if (file) {
        for (size_t i = 0; i < count && ok; ++i) {
            const Bug *bug = &bugs[i];
            ok = fprintf(file, "%ld\t%s\t%s\t%s\t%s\n",
                         bug->id, bug->status, bug->priority,
                         bug->title, bug->description) >= 0;
        }
        if (ok)
            ok = fflush(file) == 0 && fsync(fd) == 0;
        if (fclose(file) != 0)
            ok = 0;
    } else {
        close(fd);
    }

    if (ok)
        ok = rename(temporary, DATABASE) == 0;
    if (!ok) {
        perror("Saving database");
        unlink(temporary);
    }
    return ok;
}

static void usage(FILE *output)
{
    fputs("Usage:\n"
          "  bugtracker add <priority> <title> <description>\n"
          "  bugtracker list\n"
          "  bugtracker show <id>\n"
          "  bugtracker status <id> <open|in-progress|closed>\n"
          "  bugtracker priority <id> <low|medium|high>\n"
          "  bugtracker help\n", output);
}

int main(int argc, char **argv)
{
    if (argc == 2 && (!strcmp(argv[1], "help") || !strcmp(argv[1], "--help"))) {
        usage(stdout);
        return 0;
    }

    const char *command = argc > 1 ? argv[1] : "";
    int add = !strcmp(command, "add");
    int list = !strcmp(command, "list");
    int show = !strcmp(command, "show");
    int status = !strcmp(command, "status");
    int priority = !strcmp(command, "priority");
    long id = argc >= 3 && (show || status || priority) ? parse_id(argv[2]) : 0;

    if (!(add && argc == 5 && valid_priority(argv[2]) &&
          valid_text(argv[3], 120) && valid_text(argv[4], 1000)) &&
        !(list && argc == 2) && !(show && argc == 3 && id) &&
        !(status && argc == 4 && id && valid_status(argv[3])) &&
        !(priority && argc == 4 && id && valid_priority(argv[3]))) {
        fputs("Invalid arguments. Titles and descriptions must be single-line "
              "text without tabs (120 and 1000 bytes maximum).\n", stderr);
        usage(stderr);
        return 2;
    }

    FILE *lock = fopen("bugs.tsv.lock", "a");
    if (!lock) {
        perror("Opening database lock");
        return 1;
    }
    if (flock(fileno(lock), add || status || priority ? LOCK_EX : LOCK_SH) != 0) {
        perror("Locking database");
        fclose(lock);
        return 1;
    }

    Bug *bugs = NULL;
    size_t count = 0;
    int result = 1;
    if (!load_bugs(&bugs, &count))
        goto cleanup;

    if (list) {
        if (!count)
            puts("No bugs recorded.");
        for (size_t i = 0; i < count; ++i)
            printf("#%ld [%s, %s] %s\n", bugs[i].id, bugs[i].status,
                   bugs[i].priority, bugs[i].title);
        result = 0;
    } else if (add) {
        if (count && bugs[count - 1].id == LONG_MAX) {
            fputs("No more bug IDs are available.\n", stderr);
            goto cleanup;
        }
        id = count ? bugs[count - 1].id + 1 : 1;
        Bug *next = realloc(bugs, (count + 1) * sizeof *bugs);
        if (!next) {
            perror("realloc");
            goto cleanup;
        }
        bugs = next;
        Bug *bug = &bugs[count++];
        bug->id = id;
        strcpy(bug->status, "open");
        strcpy(bug->priority, argv[2]);
        strcpy(bug->title, argv[3]);
        strcpy(bug->description, argv[4]);
        if (save_bugs(bugs, count)) {
            printf("Created bug #%ld.\n", id);
            result = 0;
        }
    } else {
        size_t i = 0;
        while (i < count && bugs[i].id != id)
            ++i;
        if (i == count) {
            fprintf(stderr, "Bug #%ld was not found.\n", id);
            goto cleanup;
        }

        Bug *bug = &bugs[i];
        if (show) {
            printf("#%ld %s\nStatus: %s\nPriority: %s\nDescription: %s\n",
                   id, bug->title, bug->status, bug->priority, bug->description);
            result = 0;
        } else {
            strcpy(status ? bug->status : bug->priority, argv[3]);
            if (save_bugs(bugs, count)) {
                printf("Bug #%ld %s set to %s.\n", id, command, argv[3]);
                result = 0;
            }
        }
    }

cleanup:
    free(bugs);
    fclose(lock);
    return result;
}
