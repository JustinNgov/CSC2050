#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <pthread.h>

typedef unsigned char BYTE;
typedef unsigned short WORD;
typedef unsigned int DWORD;
typedef unsigned int LONG;

#pragma pack(push, 1)
struct tagBITMAPFILEHEADER {
    WORD bfType;
    DWORD bfSize;
    WORD bfReserved1;
    WORD bfReserved2;
    DWORD bfOffBits;
};

struct tagBITMAPINFOHEADER {
    DWORD biSize;
    LONG biWidth;
    LONG biHeight;
    WORD biPlanes;
    WORD biBitCount;
    DWORD biCompression;
    DWORD biSizeImage;
    LONG biXPelsPerMeter;
    LONG biYPelsPerMeter;
    DWORD biClrUsed;
    DWORD biClrImportant;
};
#pragma pack(pop)

typedef struct hufflist {
    int cv;
    char binary[256];
} hufflist;

int width, height, rwb;
int factor;

BYTE *data;

hufflist hl[3][256];

int huffmanlist_count[3] = {0};

BYTE *bdata[3];

int bitCount[3] = {0};
int byteCount[3];

void decompress_worker(int channel) {
    char curr[256];
    curr[0] = 0;
    int x = 0;
    int y = 0;

    for (int i=0; i < bitCount[channel]; i++) {
        int byteindex = i/8;
        int bitPosition = i%8;
        int shift = 7 - bitPosition;
        int bit = (bdata[channel][byteindex] >> shift) & 1;

        if (bit==0) {
            strcat(curr, "0");
        }

        if (bit==1) {
            strcat(curr, "1");
        }

        for (int u=0; u < huffmanlist_count[channel]; u++) {
            if (strcmp(curr, hl[channel][u].binary) == 0) {
                BYTE cv = hl[channel][u].cv;
                data[x * 3 + y * rwb + channel] = cv * factor;
                curr[0] = 0;
                x++;

                if (x >= width) {
                    y++;
                    x = 0;
                }

                break;
            }
        }
    }
}

int main(int argc, char *argv[]) {

    struct tagBITMAPFILEHEADER fh;
    struct tagBITMAPINFOHEADER fih;

    FILE *file = fopen(argv[1], "rb");

    fread(&fh, sizeof(fh), 1, file);
    fread(&fih, sizeof(fih), 1, file);
    fread(&factor, sizeof(int), 1, file);

    width = fih.biWidth;
    height = fih.biHeight;

    rwb = 3 * width;
    rwb += (4 - rwb % 4) % 4;

    int imageSize = rwb * height;

    data = calloc(imageSize, sizeof(BYTE));

    for (int i = 0; i < 3; i++) {
        fread(&huffmanlist_count[i], sizeof(int), 1, file);
        fread(hl[i], sizeof(hufflist), huffmanlist_count[i], file);
        fread(&bitCount[i], sizeof(int), 1, file);

        byteCount[i] = (bitCount[i] + 7) / 8;
        bdata[i] = malloc(byteCount[i]);

        fread(bdata[i], sizeof(BYTE), byteCount[i], file);
    }

    fclose(file);

    for (int i = 0; i < 3; i++) {
        decompress_worker(i);
    }

    fih.biSize = sizeof(fih);
    fih.biSizeImage = imageSize;

    fh.bfOffBits = sizeof(fh) + sizeof(fih);
    fh.bfSize = fh.bfOffBits + imageSize;
    file = fopen(argv[2], "wb");

    fwrite(&fh, sizeof(fh), 1, file);
    fwrite(&fih, sizeof(fih), 1, file);
    fwrite(data, sizeof(BYTE), imageSize, file);

    fclose(file);

    for (int i = 0; i < 3; i++) {
        free(bdata[i]);
    }

    free(data);

    return 0;
}