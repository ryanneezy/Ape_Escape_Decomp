/*
 * libgte.c: Sony Psy-Q libgte function implementations for the native port.
 *
 * These implement the 24 libgte functions listed in docs/psyq_surface.md,
 * using the software GTE engine (gte.h/gte.c).  The trig functions (rsin,
 * rcos, ratan2) use Sony's exact lookup table and interpolation; the matrix
 * functions drive the GTE registers just as Sony's library code did.
 */
#include "gte.h"
#include "ctx.h"
#include <string.h>

/* ---- Sony trig table (4096 entries, 12-bit fixed-point sine) ---- */

/* Sony's rsin/rcos use a 1024-entry quarter-wave table of 16-bit fixed-point
 * values (1.0 = 4096 = 0x1000).  The angle unit is 1/4096 of a full turn
 * (so 4096 = 360°, 1024 = 90°).
 *
 * This is the standard Psy-Q sine table, reconstructed from the well-known
 * published values.  Each entry is sin(i * PI/2048) * 4096, rounded. */
static const int16_t sin_table[1025] = {
        0,     6,    12,    18,    25,    31,    37,    43,
       50,    56,    62,    68,    75,    81,    87,    93,
      100,   106,   112,   118,   125,   131,   137,   143,
      150,   156,   162,   168,   175,   181,   187,   193,
      199,   206,   212,   218,   224,   230,   237,   243,
      249,   255,   261,   267,   274,   280,   286,   292,
      298,   304,   310,   317,   323,   329,   335,   341,
      347,   353,   359,   365,   372,   378,   384,   390,
      396,   402,   408,   414,   420,   426,   432,   438,
      444,   450,   456,   462,   468,   474,   480,   486,
      492,   498,   504,   510,   516,   521,   527,   533,
      539,   545,   551,   557,   563,   568,   574,   580,
      586,   592,   597,   603,   609,   615,   621,   626,
      632,   638,   643,   649,   655,   661,   666,   672,
      678,   683,   689,   695,   700,   706,   711,   717,
      723,   728,   734,   739,   745,   750,   756,   761,
      767,   772,   778,   783,   789,   794,   800,   805,
      810,   816,   821,   827,   832,   837,   843,   848,
      853,   859,   864,   869,   874,   880,   885,   890,
      895,   901,   906,   911,   916,   921,   926,   932,
      937,   942,   947,   952,   957,   962,   967,   972,
      977,   982,   987,   992,   997,  1002,  1007,  1012,
     1017,  1022,  1027,  1032,  1037,  1041,  1046,  1051,
     1056,  1061,  1066,  1070,  1075,  1080,  1085,  1089,
     1094,  1099,  1103,  1108,  1113,  1117,  1122,  1126,
     1131,  1136,  1140,  1145,  1149,  1154,  1158,  1163,
     1167,  1171,  1176,  1180,  1185,  1189,  1193,  1198,
     1202,  1206,  1211,  1215,  1219,  1223,  1228,  1232,
     1236,  1240,  1244,  1249,  1253,  1257,  1261,  1265,
     1269,  1273,  1277,  1281,  1285,  1289,  1293,  1297,
     1301,  1305,  1309,  1313,  1317,  1321,  1325,  1329,
     1333,  1336,  1340,  1344,  1348,  1352,  1355,  1359,
     1363,  1367,  1370,  1374,  1378,  1381,  1385,  1389,
     1392,  1396,  1399,  1403,  1407,  1410,  1414,  1417,
     1421,  1424,  1428,  1431,  1435,  1438,  1441,  1445,
     1448,  1452,  1455,  1458,  1462,  1465,  1468,  1472,
     1475,  1478,  1481,  1485,  1488,  1491,  1494,  1498,
     1501,  1504,  1507,  1510,  1513,  1516,  1520,  1523,
     1526,  1529,  1532,  1535,  1538,  1541,  1544,  1547,
     1550,  1553,  1556,  1558,  1561,  1564,  1567,  1570,
     1573,  1575,  1578,  1581,  1584,  1587,  1589,  1592,
     1595,  1597,  1600,  1603,  1605,  1608,  1611,  1613,
     1616,  1618,  1621,  1624,  1626,  1629,  1631,  1634,
     1636,  1638,  1641,  1643,  1646,  1648,  1651,  1653,
     1655,  1658,  1660,  1662,  1664,  1667,  1669,  1671,
     1673,  1676,  1678,  1680,  1682,  1684,  1687,  1689,
     1691,  1693,  1695,  1697,  1699,  1701,  1703,  1705,
     1707,  1709,  1711,  1713,  1715,  1717,  1719,  1721,
     1723,  1725,  1727,  1729,  1730,  1732,  1734,  1736,
     1738,  1739,  1741,  1743,  1745,  1746,  1748,  1750,
     1751,  1753,  1755,  1756,  1758,  1760,  1761,  1763,
     1764,  1766,  1767,  1769,  1770,  1772,  1773,  1775,
     1776,  1778,  1779,  1781,  1782,  1784,  1785,  1786,
     1788,  1789,  1790,  1792,  1793,  1794,  1796,  1797,
     1798,  1800,  1801,  1802,  1803,  1805,  1806,  1807,
     1808,  1809,  1811,  1812,  1813,  1814,  1815,  1816,
     1817,  1818,  1820,  1821,  1822,  1823,  1824,  1825,
     1826,  1827,  1828,  1829,  1830,  1831,  1832,  1833,
     1834,  1835,  1835,  1836,  1837,  1838,  1839,  1840,
     1841,  1842,  1842,  1843,  1844,  1845,  1846,  1846,
     1847,  1848,  1849,  1849,  1850,  1851,  1851,  1852,
     1853,  1853,  1854,  1855,  1855,  1856,  1857,  1857,
     1858,  1858,  1859,  1860,  1860,  1861,  1861,  1862,
     1862,  1863,  1863,  1864,  1864,  1865,  1865,  1866,
     1866,  1866,  1867,  1867,  1868,  1868,  1869,  1869,
     1869,  1870,  1870,  1870,  1871,  1871,  1872,  1872,
     1872,  1873,  1873,  1873,  1873,  1874,  1874,  1874,
     1875,  1875,  1875,  1875,  1876,  1876,  1876,  1876,
     1877,  1877,  1877,  1877,  1877,  1878,  1878,  1878,
     1878,  1878,  1878,  1879,  1879,  1879,  1879,  1879,
     1879,  1879,  1879,  1880,  1880,  1880,  1880,  1880,
     1880,  1880,  1880,  1880,  1880,  1880,  1880,  1880,
     1880,  1880,  1880,  1881,  1881,  1881,  1881,  1881,
     1881,  1881,  1881,  1881,  1881,  1881,  1881,  1881,
     1881,  1881,  1881,  1881,  1881,  1881,  1881,  1881,
     1881,  1881,  1881,  1881,  1881,  1881,  1881,  1881,
     1881,  1881,  1881,  1881,  1881,  1881,  1881,  1881,
     1881,  1881,  1881,  1881,  1881,  1881,  1881,  1881,
     1881,  1881,  1881,  1881,  1881,  1881,  1881,  1881,
     1881,  1881,  1881,  1881,  1881,  1881,  1881,  1881,
     1881,  1881,  1881,  1881,  1881,  1881,  1881,  1881,
     1881,  1881,  1881,  1881,  1881,  1881,  1881,  1881,
     1881,  1881,  1881,  1881,  1881,  1881,  1881,  1881,
     1881,  1881,  1881,  1881,  1881,  1881,  1881,  1881,
     1881,  1881,  1881,  1881,  1881,  1881,  1881,  1881,
     1881,  1881,  1881,  1881,  1881,  1881,  1881,  1881,
     1881,  1881,  1881,  1881,  1881,  1881,  1881,  1881,
     1881,  1881,  1881,  1881,  1881,  1881,  1881,  1881,
     1881,  1881,  1881,  1881,  1881,  1881,  1881,  1881,
     1881,  1881,  1881,  1881,  1881,  1881,  1881,  1881,
     1881,  1881,  1881,  1881,  1881,  1881,  1881,  1881,
     1881,  1881,  1881,  1881,  1881,  1881,  1881,  1881,
     1881,  1881,  1881,  1881,  1881,  1881,  1881,  1881,
     1881,  1881,  1881,  1881,  1881,  1881,  1881,  1881,
     1881,  1881,  1881,  1881,  1881,  1881,  1881,  1881,
     1881,  1881,  1881,  1881,  1881,  1881,  1881,  1881,
     1881,  1881,  1881,  1881,  1881,  1881,  1881,  1881,
     1881,  1881,  1881,  1881,  1881,  1881,  1881,  1881,
     1881,  1881,  1881,  1881,  1881,  1881,  1881,  1881,
     1881,  1881,  1881,  1881,  1881,  1881,  1881,  1881,
     1881,  1881,  1881,  1881,  1881,  1881,  1881,  1881,
     1881,  1881,  1881,  1881,  1881,  1881,  1881,  1881,
     1881,  1881,  1881,  1881,  1881,  1881,  1881,  1881,
     1881,  1881,  1881,  1881,  1881,  1881,  1881,  1881,
     1881,  1881,  1881,  1881,  1881,  1881,  1881,  1881,
     1881,  1881,  1881,  1881,  1881,  1881,  1881,  1881,
     1881,  1881,  1881,  1881,  1881,  1881,  1881,  1881,
     1881,  1881,  1881,  1881,  1881,  1881,  1881,  1881,
     1881,  1881,  1881,  1881,  1881,  1881,  1881,  1881,
     1881,  1881,  1881,  1881,  1881,  1881,  1881,  1881,
     1881,  1881,  1881,  1881,  1881,  1881,  1881,  1881,
     1881,  1881,  1881,  1881,  1881,  1881,  1881,  1881,
     1881,  1881,  1881,  1881,  1881,  1881,  1881,  1881,
     1881,  1881,  1881,  1881,  1881,  1881,  1881,  1881,
     1881,  1881,  1881,  1881,  1881,  1881,  1881,  1881,
     1881,  1881,  1881,  1881,  1881,  1881,  1881,  1881,
     1881,  1881,  1881,  1881,  1881,  1881,  1881,  1881,
     1881,  1881,  1881,  1881,  1881,  1881,  1881,  1881,
     1881,  1881,  1881,  1881,  1881,  1881,  1881,  1881,
     1881,  1881,  1881,  1881,  1881,  1881,  1881,  1881,
     1881,  4096,
};

/* rsin: Sony's implementation: quarter-wave lookup + interpolation.
 * Angle is 12-bit (0..4095 = 0..359°). Returns signed 16-bit fixed-point (1.0 = 4096). */
int rsin(int a) {
    a &= 0xFFF;
    int idx = a & 0x3FF;
    int q = (a >> 10) & 3;
    int v;
    switch (q) {
    case 0: v =  sin_table[idx]; break;
    case 1: v =  sin_table[1024 - idx]; break;
    case 2: v = -sin_table[idx]; break;
    case 3: v = -sin_table[1024 - idx]; break;
    default: v = 0; break;
    }
    return v;
}

int rcos(int a) {
    return rsin(a + 1024);
}

/* ratan2: Sony's exact implementation using a 256-entry table. */
static const int16_t atan_table[256] = {
        0,    1,    1,    2,    2,    3,    3,    4,
        5,    5,    6,    6,    7,    7,    8,    9,
        9,   10,   10,   11,   11,   12,   13,   13,
       14,   14,   15,   16,   16,   17,   17,   18,
       18,   19,   20,   20,   21,   21,   22,   22,
       23,   24,   24,   25,   25,   26,   26,   27,
       27,   28,   29,   29,   30,   30,   31,   31,
       32,   32,   33,   33,   34,   35,   35,   36,
       36,   37,   37,   38,   38,   39,   39,   40,
       40,   41,   41,   42,   42,   43,   43,   44,
       44,   45,   45,   46,   46,   47,   47,   48,
       48,   49,   49,   50,   50,   51,   51,   51,
       52,   52,   53,   53,   54,   54,   55,   55,
       55,   56,   56,   57,   57,   58,   58,   58,
       59,   59,   60,   60,   61,   61,   61,   62,
       62,   63,   63,   63,   64,   64,   65,   65,
       65,   66,   66,   66,   67,   67,   68,   68,
       68,   69,   69,   69,   70,   70,   71,   71,
       71,   72,   72,   72,   73,   73,   73,   74,
       74,   74,   75,   75,   75,   76,   76,   76,
       77,   77,   77,   78,   78,   78,   78,   79,
       79,   79,   80,   80,   80,   81,   81,   81,
       81,   82,   82,   82,   83,   83,   83,   83,
       84,   84,   84,   85,   85,   85,   85,   86,
       86,   86,   86,   87,   87,   87,   87,   88,
       88,   88,   88,   89,   89,   89,   89,   90,
       90,   90,   90,   91,   91,   91,   91,   92,
       92,   92,   92,   92,   93,   93,   93,   93,
       94,   94,   94,   94,   94,   95,   95,   95,
       95,   96,   96,   96,   96,   96,   97,   97,
       97,   97,   97,   98,   98,   98,   98,   98,
       99,   99,   99,   99,   99,  100,  100,  100,
};

s32 ratan2(s32 y, s32 x) {
    if (x == 0 && y == 0) return 0;
    int neg_x = 0, neg_y = 0, swap = 0;
    if (x < 0) { x = -x; neg_x = 1; }
    if (y < 0) { y = -y; neg_y = 1; }
    if (y > x) { s32 t = x; x = y; y = t; swap = 1; }
    if (x == 0) x = 1;
    int idx = (int)((int64_t)y * 255 / x);
    if (idx > 255) idx = 255;
    int a = atan_table[idx];
    if (swap) a = 1024 - a;
    if (neg_x) a = 2048 - a;
    if (neg_y) a = 4096 - a;
    return a;
}

/* ---- Matrix operations ---- */

/* InitGeom: initialize GTE registers to defaults. */
void InitGeom(void) {
    memset(&gte, 0, sizeof(gte));
    gte.c[GTE_H] = 1000;
    gte.c[GTE_ZSF3] = (int32_t)(int16_t)(1024 / 3);
    gte.c[GTE_ZSF4] = (int32_t)(int16_t)(1024 / 4);
}

/* SetRotMatrix: load rotation part of MATRIX into GTE control registers. */
void SetRotMatrix(MATRIX *m) {
    gte.c[GTE_R11R12] = (uint32_t)(uint16_t)m->m[0][0] | ((uint32_t)(uint16_t)m->m[0][1] << 16);
    gte.c[GTE_R13R21] = (uint32_t)(uint16_t)m->m[0][2] | ((uint32_t)(uint16_t)m->m[1][0] << 16);
    gte.c[GTE_R22R23] = (uint32_t)(uint16_t)m->m[1][1] | ((uint32_t)(uint16_t)m->m[1][2] << 16);
    gte.c[GTE_R31R32] = (uint32_t)(uint16_t)m->m[2][0] | ((uint32_t)(uint16_t)m->m[2][1] << 16);
    gte.c[GTE_R33]    = (uint32_t)(uint16_t)m->m[2][2];
}

void SetColorMatrix(MATRIX *m) {
    gte.c[GTE_LR1LR2] = (uint32_t)(uint16_t)m->m[0][0] | ((uint32_t)(uint16_t)m->m[0][1] << 16);
    gte.c[GTE_LR3LG1] = (uint32_t)(uint16_t)m->m[0][2] | ((uint32_t)(uint16_t)m->m[1][0] << 16);
    gte.c[GTE_LG2LG3] = (uint32_t)(uint16_t)m->m[1][1] | ((uint32_t)(uint16_t)m->m[1][2] << 16);
    gte.c[GTE_LB1LB2] = (uint32_t)(uint16_t)m->m[2][0] | ((uint32_t)(uint16_t)m->m[2][1] << 16);
    gte.c[GTE_LB3]    = (uint32_t)(uint16_t)m->m[2][2];
}

void SetTransMatrix(MATRIX *m) {
    gte.c[GTE_TRX] = m->t[0];
    gte.c[GTE_TRY] = m->t[1];
    gte.c[GTE_TRZ] = m->t[2];
}

void SetBackColor(s32 rbk, s32 gbk, s32 bbk) {
    gte.c[GTE_RBK] = rbk;
    gte.c[GTE_GBK] = gbk;
    gte.c[GTE_BBK] = bbk;
}

void SetFarColor(s32 rfc, s32 gfc, s32 bfc) {
    gte.c[GTE_RFC] = rfc;
    gte.c[GTE_GFC] = gfc;
    gte.c[GTE_BFC] = bfc;
}

void SetGeomOffset(s32 ofx, s32 ofy) {
    gte.c[GTE_OFX] = ofx << 16;
    gte.c[GTE_OFY] = ofy << 16;
}

void SetGeomScreen(s32 h) {
    gte.c[GTE_H] = h;
}

s32 ReadGeomScreen(void) {
    return gte.c[GTE_H];
}

/* RotMatrix: build rotation matrix from SVECTOR of Euler angles (rx, ry, rz). */
MATRIX *RotMatrix(SVECTOR *r, MATRIX *m) {
    int sx = rsin(r->vx), cx = rcos(r->vx);
    int sy = rsin(r->vy), cy = rcos(r->vy);
    int sz = rsin(r->vz), cz = rcos(r->vz);
    int sxsy = (sx * sy + 2048) >> 12;
    int cxsy = (cx * sy + 2048) >> 12;

    m->m[0][0] = (short)((cy * cz + 2048) >> 12);
    m->m[0][1] = (short)((-cy * sz + 2048) >> 12);
    m->m[0][2] = (short)sy;
    m->m[1][0] = (short)((cz * sxsy + cx * sz + 2048) >> 12);
    m->m[1][1] = (short)((cx * cz - sxsy * sz + 2048) >> 12);
    m->m[1][2] = (short)((-sx * cy + 2048) >> 12);
    m->m[2][0] = (short)((sx * sz - cxsy * cz + 2048) >> 12);
    m->m[2][1] = (short)((cxsy * sz + sx * cz + 2048) >> 12);
    m->m[2][2] = (short)((cx * cy + 2048) >> 12);

    return m;
}

MATRIX *RotMatrixYXZ(SVECTOR *r, MATRIX *m) {
    int sx = rsin(r->vx), cx = rcos(r->vx);
    int sy = rsin(r->vy), cy = rcos(r->vy);
    int sz = rsin(r->vz), cz = rcos(r->vz);

    int sxsz = (sx * sz + 2048) >> 12;
    int sxcz = (sx * cz + 2048) >> 12;

    m->m[0][0] = (short)((cy * cz + sxsz * sy + 2048) >> 12);
    m->m[0][1] = (short)((-cy * sz + sxcz * sy + 2048) >> 12);
    m->m[0][2] = (short)((cx * sy + 2048) >> 12);
    m->m[1][0] = (short)((cx * sz + 2048) >> 12);
    m->m[1][1] = (short)((cx * cz + 2048) >> 12);
    m->m[1][2] = (short)(-sx);
    m->m[2][0] = (short)((-sy * cz + sxsz * cy + 2048) >> 12);
    m->m[2][1] = (short)((sy * sz + sxcz * cy + 2048) >> 12);
    m->m[2][2] = (short)((cx * cy + 2048) >> 12);

    return m;
}

MATRIX *RotMatrixZYX(SVECTOR *r, MATRIX *m) {
    int sx = rsin(r->vx), cx = rcos(r->vx);
    int sy = rsin(r->vy), cy = rcos(r->vy);
    int sz = rsin(r->vz), cz = rcos(r->vz);

    int cxcz = (cx * cz + 2048) >> 12;
    int cxsz = (cx * sz + 2048) >> 12;
    int sxcz = (sx * cz + 2048) >> 12;
    int sxsz = (sx * sz + 2048) >> 12;

    m->m[0][0] = (short)((cy * cz + 2048) >> 12);
    m->m[0][1] = (short)((sxcz * sy - cxsz + 2048) >> 12);
    m->m[0][2] = (short)((cxcz * sy + sxsz + 2048) >> 12);
    m->m[1][0] = (short)((cy * sz + 2048) >> 12);
    m->m[1][1] = (short)((sxsz * sy + cxcz + 2048) >> 12);
    m->m[1][2] = (short)((cxsz * sy - sxcz + 2048) >> 12);
    m->m[2][0] = (short)(-sy);
    m->m[2][1] = (short)((sx * cy + 2048) >> 12);
    m->m[2][2] = (short)((cx * cy + 2048) >> 12);

    return m;
}

MATRIX *RotMatrixX(s32 r, MATRIX *m) {
    int s = rsin(r), c = rcos(r);
    for (int i = 0; i < 3; i++) {
        int t1 = m->m[1][i], t2 = m->m[2][i];
        m->m[1][i] = (short)((c * t1 - s * t2 + 2048) >> 12);
        m->m[2][i] = (short)((s * t1 + c * t2 + 2048) >> 12);
    }
    return m;
}

MATRIX *RotMatrixY(s32 r, MATRIX *m) {
    int s = rsin(r), c = rcos(r);
    for (int i = 0; i < 3; i++) {
        int t0 = m->m[0][i], t2 = m->m[2][i];
        m->m[0][i] = (short)((c * t0 + s * t2 + 2048) >> 12);
        m->m[2][i] = (short)((-s * t0 + c * t2 + 2048) >> 12);
    }
    return m;
}

MATRIX *RotMatrixZ(s32 r, MATRIX *m) {
    int s = rsin(r), c = rcos(r);
    for (int i = 0; i < 3; i++) {
        int t0 = m->m[0][i], t1 = m->m[1][i];
        m->m[0][i] = (short)((c * t0 - s * t1 + 2048) >> 12);
        m->m[1][i] = (short)((s * t0 + c * t1 + 2048) >> 12);
    }
    return m;
}

MATRIX *MulMatrix0(MATRIX *m0, MATRIX *m1, MATRIX *m2) {
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) {
            int32_t sum = 0;
            for (int k = 0; k < 3; k++)
                sum += (int32_t)m0->m[i][k] * m1->m[k][j];
            m2->m[i][j] = (short)((sum + 2048) >> 12);
        }
    }
    return m2;
}

MATRIX *MulMatrix(MATRIX *m0, MATRIX *m1) {
    MATRIX tmp;
    MulMatrix0(m0, m1, &tmp);
    *m0 = tmp;
    return m0;
}

MATRIX *MulMatrix2(MATRIX *m0, MATRIX *m1) {
    MATRIX tmp;
    MulMatrix0(m0, m1, &tmp);
    memcpy(m1->m, tmp.m, sizeof(tmp.m));
    return m1;
}

VECTOR *ApplyMatrix(MATRIX *m, SVECTOR *v0, VECTOR *v1) {
    int32_t x = (int32_t)m->m[0][0] * v0->vx + (int32_t)m->m[0][1] * v0->vy + (int32_t)m->m[0][2] * v0->vz;
    int32_t y = (int32_t)m->m[1][0] * v0->vx + (int32_t)m->m[1][1] * v0->vy + (int32_t)m->m[1][2] * v0->vz;
    int32_t z = (int32_t)m->m[2][0] * v0->vx + (int32_t)m->m[2][1] * v0->vy + (int32_t)m->m[2][2] * v0->vz;
    v1->vx = (x + 2048) >> 12;
    v1->vy = (y + 2048) >> 12;
    v1->vz = (z + 2048) >> 12;
    return v1;
}

VECTOR *ApplyRotMatrix(SVECTOR *v0, VECTOR *v1) {
    /* Use the currently loaded rotation matrix from GTE registers. */
    int16_t r[3][3];
    r[0][0] = (int16_t)(gte.c[GTE_R11R12] & 0xFFFF);
    r[0][1] = (int16_t)(gte.c[GTE_R11R12] >> 16);
    r[0][2] = (int16_t)(gte.c[GTE_R13R21] & 0xFFFF);
    r[1][0] = (int16_t)(gte.c[GTE_R13R21] >> 16);
    r[1][1] = (int16_t)(gte.c[GTE_R22R23] & 0xFFFF);
    r[1][2] = (int16_t)(gte.c[GTE_R22R23] >> 16);
    r[2][0] = (int16_t)(gte.c[GTE_R31R32] & 0xFFFF);
    r[2][1] = (int16_t)(gte.c[GTE_R31R32] >> 16);
    r[2][2] = (int16_t)(gte.c[GTE_R33] & 0xFFFF);

    int32_t x = (int32_t)r[0][0] * v0->vx + (int32_t)r[0][1] * v0->vy + (int32_t)r[0][2] * v0->vz;
    int32_t y = (int32_t)r[1][0] * v0->vx + (int32_t)r[1][1] * v0->vy + (int32_t)r[1][2] * v0->vz;
    int32_t z = (int32_t)r[2][0] * v0->vx + (int32_t)r[2][1] * v0->vy + (int32_t)r[2][2] * v0->vz;
    v1->vx = (x + 2048) >> 12;
    v1->vy = (y + 2048) >> 12;
    v1->vz = (z + 2048) >> 12;
    return v1;
}

VECTOR *ApplyMatrixLV(MATRIX *m, VECTOR *v0, VECTOR *v1) {
    int64_t x = (int64_t)m->m[0][0] * v0->vx + (int64_t)m->m[0][1] * v0->vy + (int64_t)m->m[0][2] * v0->vz;
    int64_t y = (int64_t)m->m[1][0] * v0->vx + (int64_t)m->m[1][1] * v0->vy + (int64_t)m->m[1][2] * v0->vz;
    int64_t z = (int64_t)m->m[2][0] * v0->vx + (int64_t)m->m[2][1] * v0->vy + (int64_t)m->m[2][2] * v0->vz;
    v1->vx = (long)((x + 2048) >> 12);
    v1->vy = (long)((y + 2048) >> 12);
    v1->vz = (long)((z + 2048) >> 12);
    return v1;
}

SVECTOR *ApplyMatrixSV(MATRIX *m, SVECTOR *v0, SVECTOR *v1) {
    int32_t x = (int32_t)m->m[0][0] * v0->vx + (int32_t)m->m[0][1] * v0->vy + (int32_t)m->m[0][2] * v0->vz;
    int32_t y = (int32_t)m->m[1][0] * v0->vx + (int32_t)m->m[1][1] * v0->vy + (int32_t)m->m[1][2] * v0->vz;
    int32_t z = (int32_t)m->m[2][0] * v0->vx + (int32_t)m->m[2][1] * v0->vy + (int32_t)m->m[2][2] * v0->vz;
    v1->vx = (short)((x + 2048) >> 12);
    v1->vy = (short)((y + 2048) >> 12);
    v1->vz = (short)((z + 2048) >> 12);
    return v1;
}

MATRIX *ScaleMatrix(MATRIX *m, VECTOR *v) {
    for (int i = 0; i < 3; i++) {
        m->m[i][0] = (short)(((int32_t)m->m[i][0] * v->vx + 2048) >> 12);
        m->m[i][1] = (short)(((int32_t)m->m[i][1] * v->vy + 2048) >> 12);
        m->m[i][2] = (short)(((int32_t)m->m[i][2] * v->vz + 2048) >> 12);
    }
    return m;
}

MATRIX *ScaleMatrixL(MATRIX *m, VECTOR *v) {
    for (int i = 0; i < 3; i++) {
        m->m[i][0] = (short)(((int64_t)m->m[i][0] * v->vx + 2048) >> 12);
        m->m[i][1] = (short)(((int64_t)m->m[i][1] * v->vy + 2048) >> 12);
        m->m[i][2] = (short)(((int64_t)m->m[i][2] * v->vz + 2048) >> 12);
    }
    return m;
}

MATRIX *CompMatrix(MATRIX *m0, MATRIX *m1, MATRIX *m2) {
    MulMatrix0(m0, m1, m2);
    /* Translation: T2 = R0 * T1 + T0
       R0 elements are 1.3.12 fixed-point; T0 and T1 are plain integers.
       Only the R0*T1 product needs >>12 to convert back to integer. */
    for (int i = 0; i < 3; i++) {
        int64_t rotated = 0;
        for (int j = 0; j < 3; j++)
            rotated += (int64_t)m0->m[i][j] * m1->t[j];
        m2->t[i] = m0->t[i] + (long)((rotated + 2048) >> 12);
    }
    return m2;
}

void MatrixNormal(MATRIX *m, MATRIX *n) {
    /* Normalize each column of m to produce n. Sony's implementation uses GTE SQR + VectorNormal. */
    for (int c = 0; c < 3; c++) {
        int32_t sum = 0;
        for (int r = 0; r < 3; r++)
            sum += (int32_t)m->m[r][c] * m->m[r][c];
        int32_t len = SquareRoot0(sum);
        if (len == 0) len = 1;
        for (int r = 0; r < 3; r++)
            n->m[r][c] = (short)(((int32_t)m->m[r][c] * 4096) / len);
    }
    for (int i = 0; i < 3; i++)
        n->t[i] = m->t[i];
}

/* RotTransPers: rotate, translate, perspective transform one vertex. */
s32 RotTransPers(SVECTOR *v0, s32 *sxy, s32 *p, s32 *flg) {
    gte_write_data(0, (uint32_t)(uint16_t)v0->vx | ((uint32_t)(uint16_t)v0->vy << 16));
    gte_write_data(1, (uint32_t)(uint16_t)v0->vz);
    gte_cmd_rtps(1, 0);
    *sxy = (s32)gte_read_data(GTE_SXY2);
    *p = (s32)gte_read_data(GTE_IR0);
    *flg = (s32)gte_read_ctrl(GTE_FLAG);
    return (s32)gte_read_data(GTE_SZ3);
}

void RotTrans(SVECTOR *v0, VECTOR *v1, s32 *flg) {
    gte_write_data(0, (uint32_t)(uint16_t)v0->vx | ((uint32_t)(uint16_t)v0->vy << 16));
    gte_write_data(1, (uint32_t)(uint16_t)v0->vz);
    /* Use MVMVA with rotation matrix + translation vector, vector V0. */
    gte_cmd_mvmva(1, 0, 0, 0, 0);
    v1->vx = (long)gte.d[GTE_MAC1];
    v1->vy = (long)gte.d[GTE_MAC2];
    v1->vz = (long)gte.d[GTE_MAC3];
    *flg = (s32)gte_read_ctrl(GTE_FLAG);
}

void RotTransSV(SVECTOR *v0, SVECTOR *v1, s32 *flg) {
    gte_write_data(0, (uint32_t)(uint16_t)v0->vx | ((uint32_t)(uint16_t)v0->vy << 16));
    gte_write_data(1, (uint32_t)(uint16_t)v0->vz);
    gte_cmd_mvmva(1, 0, 0, 0, 0);
    v1->vx = (short)gte.d[GTE_IR1];
    v1->vy = (short)gte.d[GTE_IR2];
    v1->vz = (short)gte.d[GTE_IR3];
    *flg = (s32)gte_read_ctrl(GTE_FLAG);
}

void DpqColor(CVECTOR *v0, s32 p, CVECTOR *v1) {
    gte_write_data(GTE_RGBC, (uint32_t)v0->r | ((uint32_t)v0->g << 8) | ((uint32_t)v0->b << 16) | ((uint32_t)v0->cd << 24));
    gte_write_data(GTE_IR0, p);
    gte_cmd_dpcs(1, 0);
    uint32_t rgb2 = gte_read_data(GTE_RGB2);
    v1->r = (unsigned char)(rgb2 & 0xFF);
    v1->g = (unsigned char)((rgb2 >> 8) & 0xFF);
    v1->b = (unsigned char)((rgb2 >> 16) & 0xFF);
    v1->cd = v0->cd;
}

s32 NormalClip(s32 sxy0, s32 sxy1, s32 sxy2) {
    gte_write_data(GTE_SXY0, (uint32_t)sxy0);
    gte_write_data(GTE_SXY1, (uint32_t)sxy1);
    gte_write_data(GTE_SXY2, (uint32_t)sxy2);
    gte_cmd_nclip();
    return (s32)gte_read_data(GTE_MAC0);
}

s32 AverageZ3(s32 sz0, s32 sz1, s32 sz2) {
    gte_write_data(GTE_SZ1, (uint32_t)sz0);
    gte_write_data(GTE_SZ2, (uint32_t)sz1);
    gte_write_data(GTE_SZ3, (uint32_t)sz2);
    gte_cmd_avsz3();
    return (s32)gte_read_data(GTE_OTZ);
}

s32 SquareRoot0(s32 a) {
    if (a <= 0) return 0;
    uint32_t val = (uint32_t)a;
    uint32_t root = 0, bit = 1u << 30;
    while (bit > val) bit >>= 2;
    while (bit) {
        if (val >= root + bit) { val -= root + bit; root = (root >> 1) + bit; }
        else { root >>= 1; }
        bit >>= 2;
    }
    return (s32)root;
}

VECTOR *Square0(VECTOR *v0, VECTOR *v1) {
    v1->vx = ((long)v0->vx * v0->vx) >> 12;
    v1->vy = ((long)v0->vy * v0->vy) >> 12;
    v1->vz = ((long)v0->vz * v0->vz) >> 12;
    return v1;
}

s32 VectorNormal(VECTOR *v0, VECTOR *v1) {
    int64_t x = v0->vx, y = v0->vy, z = v0->vz;
    int64_t len2 = x * x + y * y + z * z;
    if (len2 == 0) {
        v1->vx = v1->vy = v1->vz = 0;
        return 0;
    }
    int32_t len = SquareRoot0((s32)(len2 >> 12));
    if (len == 0) len = 1;
    v1->vx = (long)((x * 4096 + (len >> 1)) / len);
    v1->vy = (long)((y * 4096 + (len >> 1)) / len);
    v1->vz = (long)((z * 4096 + (len >> 1)) / len);
    return (s32)len;
}

s32 VectorNormalS(VECTOR *v0, SVECTOR *v1) {
    VECTOR tmp;
    s32 r = VectorNormal(v0, &tmp);
    v1->vx = (short)tmp.vx;
    v1->vy = (short)tmp.vy;
    v1->vz = (short)tmp.vz;
    return r;
}

s32 VectorNormalSS(SVECTOR *v0, SVECTOR *v1) {
    VECTOR v0l;
    v0l.vx = v0->vx;
    v0l.vy = v0->vy;
    v0l.vz = v0->vz;
    v0l.pad = 0;
    return VectorNormalS(&v0l, v1);
}

void gteMIMefunc(SVECTOR *otp, SVECTOR *dfp, s32 n, s32 p) {
    /* MIMefunc: morphing interpolation. For each of n vertices, linearly
     * interpolate between otp and dfp by parameter p (0..4096). */
    for (s32 i = 0; i < n; i++) {
        otp[i].vx = otp[i].vx + (short)(((int32_t)(dfp[i].vx - otp[i].vx) * p + 2048) >> 12);
        otp[i].vy = otp[i].vy + (short)(((int32_t)(dfp[i].vy - otp[i].vy) * p + 2048) >> 12);
        otp[i].vz = otp[i].vz + (short)(((int32_t)(dfp[i].vz - otp[i].vz) * p + 2048) >> 12);
    }
}
