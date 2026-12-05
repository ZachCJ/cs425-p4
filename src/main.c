#include "lab.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#ifdef TEST
#define main main_exclude
#endif
/**
 * @author Zachary Johnston
 * @date 12-4-2026
 * @brief 
 *  The Command Line Parsing for the Program, and checking whether the provided file can be opened and read from.
 */

static void print_usage(void)
{
    printf("Usage: myapp [-s] <capture>\n"
           "  -s         print only the flow summary\n"
           "  <capture>  a pcap file of Ethernet frames\n");
}

int main(int argc, char **argv)
{
    if (argc == 1) {
        print_usage();
        return 0;
    }

    bool summary_only = false;
    int opt;
    opterr = 0;
    while ((opt = getopt(argc, argv, "s")) != -1) {
        switch (opt) {
        case 's':
            summary_only = true;
            break;
        default:
            print_usage();
            return 1;
        }
    }

    if (optind + 1 != argc) {
        print_usage();
        return 1;
    }

    const char *capture_path = argv[optind];
    FILE *file = fopen(capture_path, "rb");
    if (file == NULL) {
        fprintf(stderr, "cannot read capture file: %s\n", capture_path);
        return 2;
    }

    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        fprintf(stderr, "cannot read capture file: %s\n", capture_path);
        return 2;
    }

    long length = ftell(file);
    if (length < 0) {
        fclose(file);
        fprintf(stderr, "cannot read capture file: %s\n", capture_path);
        return 2;
    }

    rewind(file);
    uint8_t *data = (uint8_t *)malloc(length == 0 ? 1u : (size_t)length);
    if (data == NULL) {
        fclose(file);
        fprintf(stderr, "cannot allocate capture buffer\n");
        return 2;
    }

    size_t read_length = fread(data, 1, (size_t)length, file);
    fclose(file);
    if (read_length != (size_t)length) {
        free(data);
        fprintf(stderr, "cannot read capture file: %s\n", capture_path);
        return 2;
    }

    ReportStatus status = report_capture(data, read_length, stdout, stderr, summary_only);
    free(data);
    return status == REPORT_OK ? 0 : 2;
}
