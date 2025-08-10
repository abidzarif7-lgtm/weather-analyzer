// weather_analyzer.c
// Build: gcc -std=c99 -O2 weather_analyzer.c -o weather_analyzer -lm
// Features: CSV save/load, JSON export/import, JSON Lines export/import,
//           monthly summaries, date-range filter, heat index,
//           median & percentiles, top-N hottest/rainiest reports.
// No external libraries required.

#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <stdlib.h>
#include <stdbool.h>
#include <math.h>

#define MAX_RECORDS 1000
#define CITY_MAX    32

typedef struct {
    char date[11];      // "YYYY-MM-DD"
    char city[CITY_MAX];
    float tempC;        // temperature in Celsius
    int   humidity;     // 0..100
    float rainfall;     // in mm
} Weather;

/* ---------- Prototypes ---------- */
static void read_line(const char *prompt, char *buf, size_t size);
static int  read_int_range(const char *prompt, int min, int max);
static float read_float_range(const char *prompt, float min, float max);
static bool valid_date_yyyy_mm_dd(const char *s);
static int  stricmp_ascii(const char *a, const char *b);
static const char* temp_bucket(float t);
static void press_enter(void);

/* Core */
static void add_record_interactive(Weather recs[], int *n);
static void list_records(const Weather recs[], int n);
static void overall_stats(const Weather recs[], int n);
static void search_by_city(const Weather recs[], int n);
static void sort_by_temp(Weather recs[], int n, bool ascending);
static void city_wise_averages(const Weather recs[], int n);
static void seed_sample_data(Weather recs[], int *n);

/* Heat index */
static float heat_index_c(float tempC, int rh);

/* Monthly summaries */
static void monthly_summaries(const Weather recs[], int n);

/* CSV */
static void save_csv(const char *filename, const Weather recs[], int n);
static int  load_csv(const char *filename, Weather recs[], int *n, bool replace);

/* Date-range filter */
static void filter_by_date_range(const Weather recs[], int n);

/* JSON (simple, self-parsing) */
static void save_json(const char *filename, const Weather recs[], int n, bool pretty);
static int  load_json(const char *filename, Weather recs[], int *n, bool replace);

/* JSON Lines */
static void save_jsonl(const char *filename, const Weather recs[], int n);
static int  load_jsonl(const char *filename, Weather recs[], int *n, bool replace);

/* Median & percentiles */
static void advanced_stats(const Weather recs[], int n);
static float percentile_of_field(const Weather recs[], int n, char field, float p);
static float percentile_on_array(float *arr, int n, float p);

/* Top-N reports */
static void top_n_report(const Weather recs[], int n);

/* UI */
static void print_menu(void) {
    puts("\n==== Weather Analyzer ====");
    puts("1) Add record");
    puts("2) List all records");
    puts("3) Overall stats");
    puts("4) Search by city");
    puts("5) City-wise averages");
    puts("6) Sort by temperature (ascending)");
    puts("7) Sort by temperature (descending)");
    puts("8) Seed with sample data");
    puts("9) Save to CSV");
    puts("10) Load from CSV (append/replace)");
    puts("11) Monthly summaries (YYYY-MM)");
    puts("12) Filter by date range");
    puts("13) Export to JSON");
    puts("14) Import from JSON (append/replace)");
    puts("15) Advanced stats (median & percentiles)");
    puts("16) Export to JSON Lines (.jsonl)");
    puts("17) Import from JSON Lines (.jsonl) (append/replace)");
    puts("18) Top-N hottest / rainiest days");
    puts("0) Exit");
}

int main(void) {
    Weather recs[MAX_RECORDS];
    int n = 0;

    puts("Welcome to Weather Analyzer!");
    for (;;) {
        print_menu();
        int choice = read_int_range("Choose: ", 0, 18);
        if (choice == 0) { puts("Goodbye!"); break; }

        switch (choice) {
            case 1: add_record_interactive(recs, &n); break;
            case 2: list_records(recs, n); press_enter(); break;
            case 3: overall_stats(recs, n); press_enter(); break;
            case 4: search_by_city(recs, n); press_enter(); break;
            case 5: city_wise_averages(recs, n); press_enter(); break;
            case 6: sort_by_temp(recs, n, true); puts("Sorted ascending by temperature."); press_enter(); break;
            case 7: sort_by_temp(recs, n, false); puts("Sorted descending by temperature."); press_enter(); break;
            case 8: seed_sample_data(recs, &n); press_enter(); break;
            case 9: {
                char name[256]; read_line("CSV filename to save (e.g., data.csv): ", name, sizeof name);
                if (name[0]) save_csv(name, recs, n);
                press_enter();
            } break;
            case 10: {
                char name[256]; read_line("CSV filename to load (e.g., data.csv): ", name, sizeof name);
                if (!name[0]) { puts("No filename given."); press_enter(); break; }
                int mode = read_int_range("1=Append, 2=Replace: ", 1, 2);
                int added = load_csv(name, recs, &n, mode==2);
                if (added >= 0) printf("Loaded %d record(s). Total now: %d\n", added, n);
                press_enter();
            } break;
            case 11: monthly_summaries(recs, n); press_enter(); break;
            case 12: filter_by_date_range(recs, n); break;
            case 13: {
                char name[256]; read_line("JSON filename to save (e.g., data.json): ", name, sizeof name);
                if (name[0]) save_json(name, recs, n, true);
                press_enter();
            } break;
            case 14: {
                char name[256]; read_line("JSON filename to load (e.g., data.json): ", name, sizeof name);
                if (!name[0]) { puts("No filename given."); press_enter(); break; }
                int mode = read_int_range("1=Append, 2=Replace: ", 1, 2);
                int added = load_json(name, recs, &n, mode==2);
                if (added >= 0) printf("Loaded %d record(s). Total now: %d\n", added, n);
                press_enter();
            } break;
            case 15: advanced_stats(recs, n); press_enter(); break;
            case 16: {
                char name[256]; read_line("JSONL filename to save (e.g., data.jsonl): ", name, sizeof name);
                if (name[0]) save_jsonl(name, recs, n);
                press_enter();
            } break;
            case 17: {
                char name[256]; read_line("JSONL filename to load (e.g., data.jsonl): ", name, sizeof name);
                if (!name[0]) { puts("No filename given."); press_enter(); break; }
                int mode = read_int_range("1=Append, 2=Replace: ", 1, 2);
                int added = load_jsonl(name, recs, &n, mode==2);
                if (added >= 0) printf("Loaded %d record(s). Total now: %d\n", added, n);
                press_enter();
            } break;
            case 18: top_n_report(recs, n); press_enter(); break;
            default: puts("Invalid choice.");
        }
    }
    return 0;
}

/* ------------------ I/O helpers ------------------ */

static void read_line(const char *prompt, char *buf, size_t size) {
    if (prompt) { fputs(prompt, stdout); fflush(stdout); }
    if (fgets(buf, (int)size, stdin) == NULL) { clearerr(stdin); buf[0] = '\0'; return; }
    size_t len = strlen(buf);
    if (len && (buf[len-1] == '\n' || buf[len-1] == '\r')) buf[--len] = '\0';
}

static int read_int_range(const char *prompt, int min, int max) {
    char line[64];
    for (;;) {
        read_line(prompt, line, sizeof line);
        char *end; long v = strtol(line, &end, 10);
        if (end > line && *end == '\0' && v >= min && v <= max) return (int)v;
        printf("Please enter an integer in [%d..%d].\n", min, max);
    }
}

static float read_float_range(const char *prompt, float min, float max) {
    char line[64];
    for (;;) {
        read_line(prompt, line, sizeof line);
        char *end; float v = strtof(line, &end);
        if (end > line && *end == '\0' && v >= min && v <= max) return v;
        printf("Please enter a number in [%.2f..%.2f].\n", min, max);
    }
}

static bool valid_date_yyyy_mm_dd(const char *s) {
    if (strlen(s) != 10) return false;
    if (s[4] != '-' || s[7] != '-') return false;
    for (int i = 0; i < 10; ++i) {
        if (i == 4 || i == 7) continue;
        if (!isdigit((unsigned char)s[i])) return false;
    }
    int y = (s[0]-'0')*1000 + (s[1]-'0')*100 + (s[2]-'0')*10 + (s[3]-'0');
    int m = (s[5]-'0')*10 + (s[6]-'0');
    int d = (s[8]-'0')*10 + (s[9]-'0');
    if (y < 1900 || y > 2100) return false;
    if (m < 1 || m > 12) return false;
    if (d < 1 || d > 31) return false;
    return true;
}

static int stricmp_ascii(const char *a, const char *b) {
    for (;; a++, b++) {
        unsigned char ca = (unsigned char)*a;
        unsigned char cb = (unsigned char)*b;
        int da = tolower(ca), db = tolower(cb);
        if (da != db) return da - db;
        if (ca == '\0' || cb == '\0') return 0;
    }
}

static const char* temp_bucket(float t) {
    static const char *buckets[] = {"Cold", "Mild", "Warm", "Hot"};
    if (t < 10.0f) return buckets[0];
    if (t < 25.0f) return buckets[1];
    if (t < 35.0f) return buckets[2];
    return buckets[3];
}

static void press_enter(void) {
    puts("\n(Press Enter to continue)");
    int c; while ((c = getchar()) != '\n' && c != EOF) {}
}

/* ------------------ Core features ------------------ */

static void add_record_interactive(Weather recs[], int *n) {
    if (*n >= MAX_RECORDS) { puts("Storage full."); return; }
    Weather w;
    for (;;) {
        read_line("Date (YYYY-MM-DD): ", w.date, sizeof w.date);
        if (valid_date_yyyy_mm_dd(w.date)) break;
        puts("Invalid date format.");
    }
    read_line("City: ", w.city, sizeof w.city);
    {   // trim
        size_t start = 0; while (isspace((unsigned char)w.city[start])) start++;
        if (start) memmove(w.city, w.city + start, strlen(w.city + start) + 1);
        size_t len = strlen(w.city); while (len && isspace((unsigned char)w.city[len-1])) w.city[--len] = '\0';
    }
    w.tempC   = read_float_range("Temperature (°C): ", -60.0f, 60.0f);
    w.humidity= read_int_range("Humidity (%): ", 0, 100);
    w.rainfall= read_float_range("Rainfall (mm): ", 0.0f, 2000.0f);

    recs[*n] = w; (*n)++;
    printf("Added: %s  %-16s  %6.1f°C  %3d%%  %7.1f mm  [%s]\n",
           w.date, w.city, w.tempC, w.humidity, w.rainfall, temp_bucket(w.tempC));
}

static void list_records(const Weather recs[], int n) {
    if (n == 0) { puts("No records."); return; }
    puts("\n#   Date        City               Temp(°C)  Hum(%)  Rain(mm)  HI(°C)  Bucket");
    puts("----------------------------------------------------------------------------");
    for (int i = 0; i < n; ++i) {
        float hi = heat_index_c(recs[i].tempC, recs[i].humidity);
        printf("%-3d %-10s  %-16s %8.1f  %6d  %8.1f  %6.1f  %-6s\n",
               i+1, recs[i].date, recs[i].city, recs[i].tempC,
               recs[i].humidity, recs[i].rainfall, hi, temp_bucket(recs[i].tempC));
    }
}

static void overall_stats(const Weather recs[], int n) {
    if (n == 0) { puts("No records."); return; }
    float sumT = 0.0f, sumR = 0.0f, sumHI = 0.0f; long sumH = 0; int minIdx = 0, maxIdx = 0;
    for (int i = 0; i < n; ++i) {
        sumT += recs[i].tempC; sumH += recs[i].humidity; sumR += recs[i].rainfall; sumHI += heat_index_c(recs[i].tempC, recs[i].humidity);
        if (recs[i].tempC < recs[minIdx].tempC) minIdx = i; if (recs[i].tempC > recs[maxIdx].tempC) maxIdx = i;
    }
    printf("\nRecords: %d\n", n);
    printf("Average temp:     %.2f °C\n", sumT / n);
    printf("Average humidity: %.2f %%\n", (double)sumH / n);
    printf("Average HI:       %.2f °C\n", sumHI / n);
    printf("Total rainfall:   %.1f mm\n", sumR);
    printf("Min temp: %.1f °C on %s (%s)\n", recs[minIdx].tempC, recs[minIdx].date, recs[minIdx].city);
    printf("Max temp: %.1f °C on %s (%s)\n", recs[maxIdx].tempC, recs[maxIdx].date, recs[maxIdx].city);
}

static void search_by_city(const Weather recs[], int n) {
    if (n == 0) { puts("No records."); return; }
    char needle[CITY_MAX]; read_line("City to search: ", needle, sizeof needle);
    if (needle[0] == '\0') { puts("Empty city."); return; }

    int found = 0; puts("\nMatches:");
    puts("#   Date        City               Temp(°C)  Hum(%)  Rain(mm)  HI(°C)");
    puts("---------------------------------------------------------------------");
    for (int i = 0; i < n; ++i) {
        if (stricmp_ascii(recs[i].city, needle) == 0) {
            printf("%-3d %-10s  %-16s %8.1f  %6d  %8.1f  %6.1f\n",
                   i+1, recs[i].date, recs[i].city, recs[i].tempC,
                   recs[i].humidity, recs[i].rainfall, heat_index_c(recs[i].tempC, recs[i].humidity));
            found++;
        }
    }
    if (!found) puts("No records for that city.");
}

static void sort_by_temp(Weather recs[], int n, bool ascending) {
    if (n < 2) return;
    for (int i = 0; i < n - 1; ++i) {
        for (int j = 0; j < n - 1 - i; ++j) {
            bool out_of_order = ascending ? (recs[j].tempC > recs[j+1].tempC)
                                          : (recs[j].tempC < recs[j+1].tempC);
            if (out_of_order) { Weather t = recs[j]; recs[j] = recs[j+1]; recs[j+1] = t; }
        }
    }
}

static void city_wise_averages(const Weather recs[], int n) {
    if (n == 0) { puts("No records."); return; }

    char cities[MAX_RECORDS][CITY_MAX]; int cityCount = 0;
    for (int i = 0; i < n; ++i) {
        bool seen = false; for (int c = 0; c < cityCount; ++c) if (stricmp_ascii(recs[i].city, cities[c]) == 0) { seen = true; break; }
        if (!seen && cityCount < MAX_RECORDS) { strncpy(cities[cityCount], recs[i].city, CITY_MAX - 1); cities[cityCount][CITY_MAX - 1] = '\0'; cityCount++; }
    }

    puts("\nCity-wise averages:");
    puts("City               Avg Temp(°C)  Avg Hum(%)  Avg HI(°C)  Total Rain(mm)");
    puts("-----------------------------------------------------------------------");
    for (int c = 0; c < cityCount; ++c) {
        float sumT = 0.0f, sumR = 0.0f, sumHI = 0.0f; long sumH = 0; int count = 0;
        for (int i = 0; i < n; ++i) if (stricmp_ascii(recs[i].city, cities[c]) == 0) {
            sumT += recs[i].tempC; sumH += recs[i].humidity; sumR += recs[i].rainfall; sumHI += heat_index_c(recs[i].tempC, recs[i].humidity); count++;
        }
        if (count) printf("%-18s %12.2f  %10.2f  %10.2f  %14.1f\n", cities[c], sumT / count, (double)sumH / count, sumHI / count, sumR);
    }
}

static void seed_sample_data(Weather recs[], int *n) {
    static const Weather samples[] = {
        {"2025-08-01", "Dhaka",       33.5f, 72,  12.0f},
        {"2025-08-02", "Chattogram",  30.2f, 80,  55.0f},
        {"2025-08-03", "Rajshahi",    36.8f, 58,   2.5f},
        {"2025-08-04", "Sylhet",      28.9f, 88, 120.0f},
        {"2025-08-05", "Khulna",      31.1f, 70,  15.0f},
        {"2025-08-06", "Dhaka",       34.2f, 69,   0.0f},
        {"2025-08-07", "Barishal",    29.7f, 83,  64.3f},
        {"2025-08-08", "Rangpur",     27.5f, 90, 140.0f}
    };
    int canCopy = (int)(sizeof(samples)/sizeof(samples[0]));
    int space   = MAX_RECORDS - *n;
    if (space <= 0) { puts("No space to add samples."); return; }
    if (canCopy > space) canCopy = space;
    for (int i = 0; i < canCopy; ++i) recs[*n + i] = samples[i];
    *n += canCopy;
    printf("Seeded %d sample records. Total now: %d\n", canCopy, *n);
}

/* ------------------ Heat Index (Feels-Like °C) ------------------ */
static float heat_index_c(float tempC, int rh) {
    float T_f = tempC * 9.0f / 5.0f + 32.0f;
    float HI_f;
    if (T_f < 80.0f) {
        HI_f = 0.5f * (T_f + 61.0f + (T_f - 68.0f)*1.2f + rh*0.094f);
        if (HI_f < T_f) HI_f = T_f;
    } else {
        float T = T_f, R = (float)rh;
        HI_f = -42.379f + 2.04901523f*T + 10.14333127f*R
             - 0.22475541f*T*R - 0.00683783f*T*T - 0.05481717f*R*R
             + 0.00122874f*T*T*R + 0.00085282f*T*R*R - 0.00000199f*T*T*R*R;
        if (R < 13.0f && T >= 80.0f && T <= 112.0f) {
            float adj = ((13.0f - R) / 4.0f) * sqrtf((17.0f - fabsf(T - 95.0f)) / 17.0f);
            HI_f -= adj;
        } else if (R > 85.0f && T >= 80.0f && T <= 87.0f) {
            float adj = ((R - 85.0f) / 10.0f) * ((87.0f - T) / 5.0f);
            HI_f += adj;
        }
        if (HI_f < T_f) HI_f = T_f;
    }
    return (HI_f - 32.0f) * 5.0f / 9.0f;
}

/* ------------------ Monthly summaries ------------------ */
static void monthly_summaries(const Weather recs[], int n) {
    if (n == 0) { puts("No records."); return; }

    char months[MAX_RECORDS][8]; // "YYYY-MM" + '\0'
    int mcount = 0;

    for (int i = 0; i < n; ++i) {
        if (!valid_date_yyyy_mm_dd(recs[i].date)) continue;
        char ym[8]; memcpy(ym, recs[i].date, 7); ym[7] = '\0';
        bool seen = false; for (int k = 0; k < mcount; ++k) if (strcmp(months[k], ym) == 0) { seen = true; break; }
        if (!seen) { strncpy(months[mcount], ym, sizeof months[mcount]-1); months[mcount][sizeof months[mcount]-1] = '\0'; mcount++; }
    }

    if (mcount == 0) { puts("No valid dates to summarize."); return; }

    puts("\nMonthly summaries (YYYY-MM):");
    puts("Month     Days  Avg Temp(°C)  Avg Hum(%)  Avg HI(°C)  Total Rain(mm)");
    puts("---------------------------------------------------------------------");
    for (int k = 0; k < mcount; ++k) {
        float sumT = 0.0f, sumR = 0.0f, sumHI = 0.0f; long sumH = 0; int count = 0;
        for (int i = 0; i < n; ++i) if (strncmp(recs[i].date, months[k], 7) == 0) {
            sumT += recs[i].tempC; sumH += recs[i].humidity; sumR += recs[i].rainfall; sumHI += heat_index_c(recs[i].tempC, recs[i].humidity); count++;
        }
        if (count) printf("%-9s %4d  %12.2f  %10.2f  %10.2f  %14.1f\n", months[k], count, sumT/count, (double)sumH/count, sumHI/count, sumR);
    }
}

/* ------------------ CSV save/load ------------------ */

static void save_csv(const char *filename, const Weather recs[], int n) {
    if (!filename || !filename[0]) { puts("No filename."); return; }
    FILE *fp = fopen(filename, "w"); if (!fp) { perror("fopen"); return; }
    fprintf(fp, "date,city,tempC,humidity,rainfall\n");
    for (int i = 0; i < n; ++i) {
        char safeCity[CITY_MAX]; strncpy(safeCity, recs[i].city, CITY_MAX-1); safeCity[CITY_MAX-1] = '\0';
        for (char *p = safeCity; *p; ++p) if (*p == ',') *p = ' ';
        fprintf(fp, "%s,%s,%.2f,%d,%.2f\n", recs[i].date, safeCity, recs[i].tempC, recs[i].humidity, recs[i].rainfall);
    }
    fclose(fp); printf("Saved %d record(s) to '%s'.\n", n, filename);
}

static bool parse_csv_line(char *line, Weather *out) {
    size_t L = strlen(line); while (L && (line[L-1]=='\n' || line[L-1]=='\r')) line[--L]='\0';
    char *tok; int field = 0;
    char date[16]={0}, city[CITY_MAX]={0}; float tempC = 0.0f, rainfall = 0.0f; int humidity = 0;
    tok = strtok(line, ",");
    while (tok) {
        switch (field) {
            case 0: strncpy(date, tok, sizeof(date)-1); break;
            case 1: strncpy(city, tok, CITY_MAX-1); break;
            case 2: tempC = strtof(tok, NULL); break;
            case 3: humidity = (int)strtol(tok, NULL, 10); break;
            case 4: rainfall = strtof(tok, NULL); break;
        }
        field++; tok = strtok(NULL, ",");
    }
    if (field < 5) return false; if (!valid_date_yyyy_mm_dd(date)) return false;
    Weather w; strncpy(w.date, date, sizeof w.date); strncpy(w.city, city, sizeof w.city); w.city[CITY_MAX-1] = '\0';
    w.tempC = tempC; w.humidity = humidity; w.rainfall = rainfall; *out = w; return true;
}

static int load_csv(const char *filename, Weather recs[], int *n, bool replace) {
    if (!filename || !filename[0]) return -1;
    FILE *fp = fopen(filename, "r"); if (!fp) { perror("fopen"); return -1; }
    if (replace) *n = 0; int count = 0; char line[512]; bool first = true;
    while (fgets(line, sizeof line, fp)) {
        if (first) { first = false; if (strstr(line, "date") && strstr(line, "city") && strstr(line, "tempC")) continue; }
        if (*n >= MAX_RECORDS) { puts("Storage full; stopping load."); break; }
        Weather w; if (parse_csv_line(line, &w)) { recs[*n] = w; (*n)++; count++; }
    }
    fclose(fp); return count;
}

/* ------------------ Date-range filter ------------------ */

static void filter_by_date_range(const Weather recs[], int n) {
    if (n == 0) { puts("No records."); press_enter(); return; }
    char start[11], end[11];
    for (;;) { read_line("Start date (YYYY-MM-DD): ", start, sizeof start); if (valid_date_yyyy_mm_dd(start)) break; puts("Invalid date."); }
    for (;;) { read_line("End date (YYYY-MM-DD): ", end, sizeof end); if (valid_date_yyyy_mm_dd(end)) break; puts("Invalid date."); }
    if (strcmp(start, end) > 0) { char tmp[11]; strcpy(tmp, start); strcpy(start, end); strcpy(end, tmp); }

    Weather sub[MAX_RECORDS]; int m = 0;
    for (int i = 0; i < n; ++i) if (strcmp(recs[i].date, start) >= 0 && strcmp(recs[i].date, end) <= 0) sub[m++] = recs[i];

    printf("\nFound %d record(s) in [%s .. %s].\n", m, start, end);
    list_records(sub, m); overall_stats(sub, m); monthly_summaries(sub, m); press_enter();
}

/* ------------------ JSON save/load ------------------ */

static void save_json(const char *filename, const Weather recs[], int n, bool pretty) {
    if (!filename || !filename[0]) { puts("No filename."); return; }
    FILE *fp = fopen(filename, "w"); if (!fp) { perror("fopen"); return; }

    if (pretty) fprintf(fp, "[\n"); else fprintf(fp, "[");
    for (int i = 0; i < n; ++i) {
        if (pretty) fprintf(fp,
            "  {\"date\":\"%s\",\"city\":\"%s\",\"tempC\":%.2f,\"humidity\":%d,\"rainfall\":%.2f}%s\n",
            recs[i].date, recs[i].city, recs[i].tempC, recs[i].humidity, recs[i].rainfall, (i==n-1?"":","));
        else fprintf(fp,
            "{\"date\":\"%s\",\"city\":\"%s\",\"tempC\":%.2f,\"humidity\":%d,\"rainfall\":%.2f}%s",
            recs[i].date, recs[i].city, recs[i].tempC, recs[i].humidity, recs[i].rainfall, (i==n-1?"":","));
    }
    if (pretty) fprintf(fp, "]\n"); else fprintf(fp, "]");
    fclose(fp); printf("Saved %d record(s) to '%s'.\n", n, filename);
}

/* Very simple JSON reader that accepts the format we write above. */
static bool json_get_string(const char *obj, const char *key, char *out, size_t outsz) {
    char pat[64]; snprintf(pat, sizeof pat, "\"%s\"", key);
    const char *p = strstr(obj, pat); if (!p) return false; p = strchr(p, ':'); if (!p) return false; p++;
    while (isspace((unsigned char)*p)) p++; if (*p != '"') return false; p++;
    size_t i = 0; while (*p && *p != '"' && i + 1 < outsz) { out[i++] = *p++; } out[i] = '\0';
    return (*p == '"');
}
static bool json_get_float(const char *obj, const char *key, float *out) {
    char pat[64]; snprintf(pat, sizeof pat, "\"%s\"", key);
    const char *p = strstr(obj, pat); if (!p) return false; p = strchr(p, ':'); if (!p) return false; p++;
    *out = strtof(p, NULL); return true;
}
static bool json_get_int(const char *obj, const char *key, int *out) {
    char pat[64]; snprintf(pat, sizeof pat, "\"%s\"", key);
    const char *p = strstr(obj, pat); if (!p) return false; p = strchr(p, ':'); if (!p) return false; p++;
    *out = (int)strtol(p, NULL, 10); return true;
}

static int load_json(const char *filename, Weather recs[], int *n, bool replace) {
    if (!filename || !filename[0]) return -1;
    FILE *fp = fopen(filename, "rb"); if (!fp) { perror("fopen"); return -1; }
    fseek(fp, 0, SEEK_END); long sz = ftell(fp); fseek(fp, 0, SEEK_SET); if (sz <= 0) { fclose(fp); return 0; }
    char *buf = (char*)malloc((size_t)sz + 1); if (!buf) { fclose(fp); puts("Out of memory."); return -1; }
    fread(buf, 1, (size_t)sz, fp); buf[sz] = '\0'; fclose(fp);

    if (replace) *n = 0; int count = 0; char *p = buf;
    while ((p = strchr(p, '{')) != NULL) {
        char *end = strchr(p, '}'); if (!end) break; size_t len = (size_t)(end - p + 1);
        char obj[1024]; if (len >= sizeof obj) { p = end + 1; continue; }
        memcpy(obj, p, len); obj[len] = '\0';

        Weather w; char date[16]={0}, city[CITY_MAX]={0}; float tempC=0.0f, rainfall=0.0f; int humidity=0;
        bool ok = json_get_string(obj, "date", date, sizeof date)
               && json_get_string(obj, "city", city, sizeof city)
               && json_get_float (obj, "tempC", &tempC)
               && json_get_int   (obj, "humidity", &humidity)
               && json_get_float (obj, "rainfall", &rainfall)
               && valid_date_yyyy_mm_dd(date);
        if (ok && *n < MAX_RECORDS) { strncpy(w.date, date, sizeof w.date); strncpy(w.city, city, sizeof w.city); w.city[CITY_MAX-1] = '\0'; w.tempC=tempC; w.humidity=humidity; w.rainfall=rainfall; recs[*n]=w; (*n)++; count++; }
        p = end + 1;
    }
    free(buf); return count;
}

/* ------------------ JSON Lines save/load ------------------ */

static void save_jsonl(const char *filename, const Weather recs[], int n) {
    if (!filename || !filename[0]) { puts("No filename."); return; }
    FILE *fp = fopen(filename, "w"); if (!fp) { perror("fopen"); return; }
    for (int i = 0; i < n; ++i) {
        fprintf(fp, "{\"date\":\"%s\",\"city\":\"%s\",\"tempC\":%.2f,\"humidity\":%d,\"rainfall\":%.2f}\n",
                recs[i].date, recs[i].city, recs[i].tempC, recs[i].humidity, recs[i].rainfall);
    }
    fclose(fp); printf("Saved %d record(s) to '%s' (JSON Lines).\n", n, filename);
}

static int load_jsonl(const char *filename, Weather recs[], int *n, bool replace) {
    if (!filename || !filename[0]) return -1;
    FILE *fp = fopen(filename, "r"); if (!fp) { perror("fopen"); return -1; }
    if (replace) *n = 0; int count = 0; char line[1024];
    while (fgets(line, sizeof line, fp)) {
        size_t L = strlen(line); while (L && (line[L-1]=='\n' || line[L-1]=='\r')) line[--L] = '\0';
        if (line[0] == '\0') continue; // skip blanks
        Weather w; char date[16]={0}, city[CITY_MAX]={0}; float tempC=0.0f, rainfall=0.0f; int humidity=0;
        bool ok = json_get_string(line, "date", date, sizeof date)
               && json_get_string(line, "city", city, sizeof city)
               && json_get_float (line, "tempC", &tempC)
               && json_get_int   (line, "humidity", &humidity)
               && json_get_float (line, "rainfall", &rainfall)
               && valid_date_yyyy_mm_dd(date);
        if (ok && *n < MAX_RECORDS) { strncpy(w.date, date, sizeof w.date); strncpy(w.city, city, sizeof w.city); w.city[CITY_MAX-1]='\0'; w.tempC=tempC; w.humidity=humidity; w.rainfall=rainfall; recs[*n]=w; (*n)++; count++; }
    }
    fclose(fp); return count;
}

/* ------------------ Median & percentiles ------------------ */

static int cmp_float(const void *a, const void *b) {
    float fa = *(const float*)a, fb = *(const float*)b; if (fa < fb) return -1; if (fa > fb) return 1; return 0;
}

static float percentile_on_array(float *arr, int n, float p) {
    if (n <= 0) return NAN; if (n == 1) return arr[0]; if (p <= 0) p = 0; if (p >= 100) p = 100;
    qsort(arr, (size_t)n, sizeof(float), cmp_float);
    double r = (p/100.0) * (n - 1); int lo = (int)floor(r), hi = (int)ceil(r); double frac = r - lo;
    return (float)((1.0 - frac)*arr[lo] + frac*arr[hi]);
}

static float percentile_of_field(const Weather recs[], int n, char field, float p) {
    if (n <= 0) return NAN; float *buf = (float*)malloc(sizeof(float)*(size_t)n); if (!buf) return NAN;
    for (int i = 0; i < n; ++i) {
        switch (field) { case 't': buf[i] = recs[i].tempC; break; case 'h': buf[i] = (float)recs[i].humidity; break; case 'r': buf[i] = recs[i].rainfall; break; default: buf[i] = 0.0f; }
    }
    float val = percentile_on_array(buf, n, p); free(buf); return val;
}

static void advanced_stats(const Weather recs[], int n) {
    if (n == 0) { puts("No records."); return; }
    const float ps[] = {10,25,50,75,90}; const int mps  = (int)(sizeof(ps)/sizeof(ps[0]));
    puts("\n--- Advanced Stats (Overall) ---");
    printf("Temp  (°C):  "); for (int i=0;i<mps;i++) printf("p%-2.0f=%6.2f  ", ps[i], percentile_of_field(recs,n,'t',ps[i])); puts("");
    printf("Humid (%%):  "); for (int i=0;i<mps;i++) printf("p%-2.0f=%6.2f  ", ps[i], percentile_of_field(recs,n,'h',ps[i])); puts("");
    printf("Rain  (mm):  "); for (int i=0;i<mps;i++) printf("p%-2.0f=%6.2f  ", ps[i], percentile_of_field(recs,n,'r',ps[i])); puts("");

    int wantCity = read_int_range("Show per-city medians? (1=Yes, 2=No): ", 1, 2);
    if (wantCity == 1) {
        char cities[MAX_RECORDS][CITY_MAX]; int cityCount = 0;
        for (int i=0;i<n;i++) { bool seen=false; for (int c=0;c<cityCount;c++) if (stricmp_ascii(recs[i].city,cities[c])==0){seen=true;break;} if (!seen) { strncpy(cities[cityCount], recs[i].city, CITY_MAX-1); cities[cityCount][CITY_MAX-1]='\0'; cityCount++; } }
        puts("\nCity                MedTemp  MedHum  MedRain"); puts("-------------------------------------------");
        for (int c=0;c<cityCount;c++) {
            int cnt=0; for (int i=0;i<n;i++) if (stricmp_ascii(recs[i].city,cities[c])==0) cnt++;
            float *t = (float*)malloc(sizeof(float)*cnt), *h = (float*)malloc(sizeof(float)*cnt), *r = (float*)malloc(sizeof(float)*cnt);
            if (!t||!h||!r){ free(t);free(h);free(r); continue; }
            int k=0; for (int i=0;i<n;i++) if (stricmp_ascii(recs[i].city,cities[c])==0) { t[k]=recs[i].tempC; h[k]=(float)recs[i].humidity; r[k]=recs[i].rainfall; k++; }
            float medT = percentile_on_array(t, cnt, 50), medH = percentile_on_array(h, cnt, 50), medR = percentile_on_array(r, cnt, 50);
            printf("%-18s %7.2f  %6.2f  %7.2f\n", cities[c], medT, medH, medR);
            free(t); free(h); free(r);
        }
    }
}

/* ------------------ Top-N reports ------------------ */

static int cmp_temp_desc(const void *a, const void *b) {
    const Weather *wa = (const Weather*)a, *wb = (const Weather*)b; if (wa->tempC < wb->tempC) return 1; if (wa->tempC > wb->tempC) return -1; return 0;
}
static int cmp_rain_desc(const void *a, const void *b) {
    const Weather *wa = (const Weather*)a, *wb = (const Weather*)b; if (wa->rainfall < wb->rainfall) return 1; if (wa->rainfall > wb->rainfall) return -1; return 0;
}

static void top_n_report(const Weather recs[], int n) {
    if (n == 0) { puts("No records."); return; }
    int which = read_int_range("Top-N by: 1=Hottest (temp), 2=Rainiest (rainfall): ", 1, 2);
    int N = read_int_range("N (1..1000): ", 1, (n<1000?n:1000));
    Weather *copy = (Weather*)malloc(sizeof(Weather)*(size_t)n); if (!copy) { puts("Out of memory."); return; }
    memcpy(copy, recs, sizeof(Weather)*(size_t)n);
    if (which == 1) qsort(copy, (size_t)n, sizeof(Weather), cmp_temp_desc);
    else qsort(copy, (size_t)n, sizeof(Weather), cmp_rain_desc);

    printf("\nTop %d %s days:\n", N, (which==1?"hottest":"rainiest"));
    puts("#   Date        City               Temp(°C)  Hum(%)  Rain(mm)");
    puts("-------------------------------------------------------------");
    for (int i = 0; i < N && i < n; ++i) {
        printf("%-3d %-10s  %-16s %8.1f  %6d  %8.1f\n", i+1, copy[i].date, copy[i].city, copy[i].tempC, copy[i].humidity, copy[i].rainfall);
    }
    free(copy);
}
