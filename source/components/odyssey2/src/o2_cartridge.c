// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      o2_cartridge.c
//      Purpose :   The Odyssey 2's cartridges.
//      Date :      1st January 2027
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Files are copies of the ROM. The cartridge hasn't got the CPU's A10, so a bank is 2K, at 400-BFF, and its second half is at C00 as well.
//      P10 and
//      P11 choose one of 4 banks. A smaller ROM hasn't got the top one of those, or either.
//
//      16K has 8, and a latch for which : a write to 80-FF of the memory outside, with P14 at 0. But if P10 is 1 it is the last, as it is at the
//      start.
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "common_module.h"
#include "storage_module.h"
#include "o2_module.h"

#define SMALLEST        (0x0800)
#define BANK            (0x0800)
#define P1_BANK         (0x03)
#define P1_NO_RAM       (0x10)

static char where[FS_MAXFILENAMESIZE+1] = "",title[CART_TITLE] = "";
static uint8_t *contents = NULL;
static int length = 0;
static uint8_t latch = 0;

const char *CARWhere(void) { return where; }
const char *CARTitle(void) { return title; }
bool CARIsIn(void) { return contents != NULL; }

uint8_t *KEEPINRAM(CARPage)(int page,uint8_t p1) {
    if (contents == NULL) return NULL;
    const int bank = (length < CART_MOST) ? p1 & P1_BANK : (p1 & 1) ? 0xFF : latch;
    return contents + ((bank * BANK + ((page == 1) ? 0 : CART_PAGE)) & (length - 1));
}

bool KEEPINRAM(CARWrite)(uint8_t address,uint8_t data,uint8_t p1) {
    if (length < CART_MOST || address < 0x80 || (p1 & P1_NO_RAM)) return false;
    latch = data;
    return true;
}

void CARReset(void) { latch = 0; }

const char *CARCheck(int32_t size) {
    if (size < SMALLEST) return "the file is too short";
    if (size > CART_MOST) return "the file is too long";
    return ((size & (size - 1)) != 0) ? "no cartridge was that size" : NULL;
}

static void _Remove(void) {
    free(contents);contents = NULL;length = 0;
    where[0] = title[0] = '\0';
}

const char *CARInsertData(const char *name,const uint8_t *data,int32_t size) {
    char newWhere[sizeof(where)];
    const char *problem = CARCheck(size);
    if (problem != NULL) return problem;
    uint8_t *copy = malloc(size);
    if (copy == NULL) return "there is no memory for it";
    memcpy(copy,data,size);
    snprintf(newWhere,sizeof(newWhere),"%s",name);                                  // (name may be where)
    _Remove();
    contents = copy;length = size;
    strcpy(where,newWhere);
    const char *last = strrchr(where,'/');
    snprintf(title,sizeof(title),"%.32s",(last == NULL) ? where : last + 1);
    char *type = strrchr(title,'.');
    if (type != NULL && type != title) *type = '\0';
    return NULL;
}

const char *CARInsert(const char *name) {
    if (name[0] == '\0') { _Remove();return NULL; }
    const int32_t h = STGIsAvailable() ? FSOpenMode((char *)name,FSMODE_READ) : -1;
    if (h < 0) return "can't open the file";
    const int32_t size = FSSize(h);
    const char *problem = CARCheck(size);
    uint8_t *data = (problem == NULL) ? malloc(size) : NULL;
    if (problem == NULL && data == NULL) problem = "there is no memory for it";
    if (problem == NULL && FSRead(h,data,size) != size) problem = "it can't be read";
    FSClose(h);
    if (problem == NULL) problem = CARInsertData(name,data,size);
    free(data);
    return problem;
}
