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

void stuff_bit(BYTE *bdata, char bin, int *bc) {
    BYTE b = 0;
    
    if (bin=='1') {
        b = 1;
    }

    int byteindex = *bc / 8;
    int lshift = 7 - *bc % 8;

    b = b << lshift;

    bdata[byteindex] = bdata[byteindex] | b;

    (*bc)++;
}

int main(int argc, char *argv[]) {

    int quality = atoi(argv[2]);

    struct tagBITMAPFILEHEADER fh;
    struct tagBITMAPINFOHEADER fih;

    FILE *file = fopen(argv[1], "rb");

    fread(&fh, sizeof(fh), 1, file);
    fread(&fih, sizeof(fih), 1, file);

    int rwb = 3 * fih.biWidth;
    rwb += (4 - rwb % 4) % 4;

    int imageSize = rwb * fih.biHeight;

    BYTE *data = malloc(imageSize);

    fseek(file, fh.bfOffBits, SEEK_SET);
    fread(data, imageSize, 1, file);

    fclose(file);

    sortarray ra[256] = {0};

    
    for (int y=0; y < fih.biHeight; y++) {
        for (int x=0; x < fih.biWidth; x++) {
            BYTE R = data[x * 3 + y * rwb + 2];
            ra[R].n++;
            ra[R].cv = R;
        }
    }

    qsort(ra, 256, sizeof(sortarray), sorter);

    te *head = NULL;

    for (int i = 255; i > 0; i--) {
        if (ra[i].n == 0) {
            continue;
        }

        te *l = ra[i].ref;
        te *r = ra[i - 1].ref;

        if (!l) {
            l = create_node(ra[i].cv, ra[i].n);
        }

        if (!r) {
            r = create_node(ra[i - 1].cv, ra[i - 1].n);
        }

        te *parent = create_node(0, l->n + r->n);

        parent->l = l;
        parent->r = r;

        ra[i].n = 0;
        ra[i].ref = NULL;

        ra[i - 1].n = parent->n;
        ra[i - 1].ref = parent;

        qsort(ra, 256, sizeof(sortarray), sorter);

        if (i==1) {
            head = parent;
        }
           
    }

    if (head == NULL) {
        head = create_node(ra[0].cv, ra[0].n);
    }

    hufflist hl[256] = {0};
    int huffmanlist_count = 0;
    char bin[256];
    bin[0] = 0;

    traversetree(hl, &huffmanlist_count, head, bin);

    free_tree(head);
    free(data);


}