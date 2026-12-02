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

typedef struct te {
    BYTE cv;
    int n;
    struct te *l;
    struct te *r;
} te;

typedef struct sortarray {
    BYTE cv;
    int n;
    te *ref;
} sortarray;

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

int sorter(const void *a, const void *b) {
    const sortarray *first = a;
    const sortarray *second = b;
    return second->n - first->n;
}

te *create_node(BYTE cv, int n) {
    te *node = malloc(sizeof(te));
    node->cv = cv;
    node->n = n;
    node->l = NULL;
    node->r = NULL;
    return node;
}

void traversetree(hufflist *hl, int *c, te *p, char *bin) {
    if (!p->l && !p->r) {
        if (strlen(bin) == 0) {
            strcpy(hl[*c].binary, "0");
        } else {
            strcpy(hl[*c].binary, bin);
        }

        hl[*c].cv = p->cv;
        (*c)++;
    }

    if (p->l) {
        strcat(bin, "0");
        traversetree(hl, c, p->l, bin);
        int len = strlen(bin);
        bin[len - 1] = 0;
    }

    if (p->r) {
        strcat(bin, "1");
        traversetree(hl, c, p->r, bin);
        int len = strlen(bin);
        bin[len - 1] = 0;
    }
}

void free_tree(te *p) {
    if (p == NULL)
        return;
    free_tree(p->l);
    free_tree(p->r);
    free(p);
}

void stuff_bit(BYTE *bdata, char bin, int *bitCount) {
    BYTE b = 0;

    if (bin=='1') {
        b = 1;
    }

    int byteindex = *bitCount / 8;
    int lshift = 7 - *bitCount % 8;

    b = b << lshift;

    bdata[byteindex] = bdata[byteindex] | b;

    (*bitCount)++;
}

void *compress_worker(void *arg) {

    int thread = *(int *)arg;

    sortarray ra[256] = {0};

    for (int y=0; y < height; y++) {
        for (int x=0; x < width; x++) {
            BYTE cv = data[x * 3 + y * rwb + thread] / factor;

            ra[cv].n++;
            ra[cv].cv = cv;
        }
    }

    qsort(ra, 256, sizeof(sortarray), sorter);

    te *head = NULL;

    for (int i=255; i>0; i--) {
        if (ra[i].n == 0) {
            continue;
        }

        te *l = ra[i].ref;
        te *r = ra[i-1].ref;

        if (!l) {
            l = create_node(ra[i].cv, ra[i].n);
        }

        if (!r) {
            r = create_node(ra[i-1].cv, ra[i-1].n);
        }

        te *parent = create_node(0, l->n + r->n);

        parent->l = l;
        parent->r = r;

        ra[i].n = 0;
        ra[i].ref = NULL;

        ra[i-1].n = parent->n;
        ra[i-1].ref = parent;

        qsort(ra, 256, sizeof(sortarray), sorter);

        if (i==1) {
            head = parent;
        }
    }

    if (head == NULL) {
        head = create_node(ra[0].cv, ra[0].n);
    }

    char bin[256];
    bin[0] = 0;

    traversetree(hl[thread], &huffmanlist_count[thread], head, bin);

    bdata[thread] = calloc(width * height, sizeof(BYTE));

    for (int y=0; y < height; y++) {
        for (int x=0; x < width; x++) {
            BYTE cv = data[x * 3 + y * rwb + thread] / factor;
            char bp[256];

            for (int i=0; i < huffmanlist_count[thread]; i++) {
                if (hl[thread][i].cv == cv) {
                    strcpy(bp, hl[thread][i].binary);
                    break;
                }
            }

            for (int i=0; i < strlen(bp); i++) {
                stuff_bit(bdata[thread], bp[i], &bitCount[thread]);
            }
        }
    }

    byteCount[thread] = (bitCount[thread]+7) / 8;

    free_tree(head);

    return NULL;
}

int main(int argc, char *argv[]) {

    int quality = atoi(argv[2]);

    factor = 11-quality;

    struct tagBITMAPFILEHEADER fh;
    struct tagBITMAPINFOHEADER fih;

    FILE *file = fopen(argv[1], "rb");

    fread(&fh, sizeof(fh), 1, file);
    fread(&fih, sizeof(fih), 1, file);

    width = fih.biWidth;
    height = fih.biHeight;

    rwb = 3 * width;
    rwb += (4 - rwb % 4) % 4;

    int imageSize = rwb * height;

    data = malloc(imageSize);

    fseek(file, fh.bfOffBits, SEEK_SET);
    fread(data, imageSize, 1, file);

    fclose(file);

    pthread_t threads[3];

    int thread[3] = {0, 1, 2};

    for (int i=0; i<3; i++) {
        pthread_create(&threads[i], NULL, compress_worker, &thread[i]);
    }

    for (int i=0; i<3; i++) {
        pthread_join(threads[i], NULL);
    }

    char filename[256];
    strcpy(filename, argv[1]);
    char *ext = strrchr(filename, '.');
    strcpy(ext, ".zzz");

    file = fopen(filename, "wb");

    fwrite(&fh, sizeof(fh), 1, file);
    fwrite(&fih, sizeof(fih), 1, file);
    fwrite(&factor, sizeof(int), 1, file);

    for (int i=0; i<3; i++) {
        fwrite(&huffmanlist_count[i], sizeof(int), 1, file);
        fwrite(hl[i], sizeof(hufflist), huffmanlist_count[i], file);
        fwrite(&bitCount[i], sizeof(int), 1, file);
        fwrite(bdata[i], sizeof(BYTE), byteCount[i], file);
    }

    fclose(file);

    for (int i=0; i<3; i++) {
        free(bdata[i]);
    }

    free(data);

    return 0;
}