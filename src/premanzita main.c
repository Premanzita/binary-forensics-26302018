#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Optional: compile with -DUSE_CURL and link with -lcurl to enable upload */
#ifdef USE_CURL
#include <curl/curl.h>
#endif

static int is_filename_char(unsigned char ch) {
    return isalnum(ch) || ch == '_';
}

static int has_known_ext(const char *p, size_t *ext_len) {
    const char *exts[] = {".dat", ".txt", ".gps"};
    for (size_t i = 0; i < sizeof(exts) / sizeof(exts[0]); i++) {
        size_t len = strlen(exts[i]);
        if (strncmp(p, exts[i], len) == 0) {
            *ext_len = len;
            return 1;
        }
    }
    return 0;
}

static int is_clean_note_char(unsigned char ch) {
    return isalnum(ch) || ch == '_' || ch == '.' || ch == '/' || ch == '-';
}

static void write_cleaned_txt(const unsigned char *buf, size_t size, FILE *out) {
    size_t i = 0;
    while (i < size) {
        if (is_filename_char(buf[i])) {
            size_t name_start = i;
            while (i < size && is_filename_char(buf[i])) {
                i++;
            }
            size_t ext_len = 0;
            if (i < size && has_known_ext((const char *)(buf + i), &ext_len)) {
                size_t name_len = (i - name_start) + ext_len;
                fwrite(buf + name_start, 1, name_len, out);
                i += ext_len;

                /* Scan following bytes for clean printable words */
                int has_note = 0;
                int in_word = 0;
                while (i < size && !is_filename_char(buf[i])) {
                    if (is_clean_note_char(buf[i])) {
                        if (!has_note) {
                            fputc('\t', out);
                            has_note = 1;
                        } else if (!in_word) {
                            fputc(' ', out);
                        }
                        fputc((char)buf[i], out);
                        in_word = 1;
                    } else {
                        in_word = 0;
                    }
                    i++;
                }
                fputc('\n', out);
                continue;
            }
        }
        i++;
    }
}

#ifdef USE_CURL
static int upload_file(const char *filepath, const char *url) {
    CURL *curl = curl_easy_init();
    if (!curl) {
        return 0;
    }

    curl_mime *form = curl_mime_init(curl);
    curl_mimepart *field = curl_mime_addpart(form);
    curl_mime_name(field, "file");
    curl_mime_filedata(field, filepath);
    curl_mime_type(field, "text/plain");

    curl_easy_setopt(curl, CURLOPT_URL, url);
    curl_easy_setopt(curl, CURLOPT_MIMEPOST, form);

    CURLcode res = curl_easy_perform(curl);
    long status_code = 0;
    if (res == CURLE_OK) {
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status_code);
        printf("Upload HTTP status: %ld\n", status_code);
    } else {
        fprintf(stderr, "Upload failed: %s\n", curl_easy_strerror(res));
    }

    curl_mime_free(form);
    curl_easy_cleanup(curl);
    return (res == CURLE_OK && status_code >= 200 && status_code < 300);
}
#endif

int main(void) {
    const char *input_path = "STUDENT_17.bin";
    const char *output_path = "STUDENT_17_clean.txt";

    FILE *in = fopen(input_path, "rb");
    if (!in) {
        perror("Failed to open input file");
        return EXIT_FAILURE;
    }

    if (fseek(in, 0, SEEK_END) != 0) {
        perror("fseek failed");
        fclose(in);
        return EXIT_FAILURE;
    }
    long file_len = ftell(in);
    if (file_len < 0) {
        perror("ftell failed");
        fclose(in);
        return EXIT_FAILURE;
    }
    rewind(in);

    unsigned char *buf = malloc((size_t)file_len > 0 ? (size_t)file_len : 1);
    if (!buf) {
        perror("malloc failed");
        fclose(in);
        return EXIT_FAILURE;
    }

    size_t read_bytes = fread(buf, 1, (size_t)file_len, in);
    fclose(in);

    FILE *out = fopen(output_path, "wb");
    if (!out) {
        perror("Failed to open output .txt file");
        free(buf);
        return EXIT_FAILURE;
    }

    write_cleaned_txt(buf, read_bytes, out);
    fclose(out);
    free(buf);

    printf("Saved cleaned text to %s\n", output_path);

#ifdef USE_CURL
    /* Replace with your real upload URL when ready */
    upload_file(output_path, "https://example.com/upload");
#endif

    return EXIT_SUCCESS;
}