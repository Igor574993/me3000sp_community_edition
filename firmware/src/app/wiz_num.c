/* 0x58018 - setup wizard number text: v as 5 digits into g_wizNumText with the decimal point
 * for dec decimals (2, 1 or none) and leading zeros dropped; w = number of digits the field
 * shows. Written out case by case in the firmware (n counts the significant digits, unused). */
#include <stdint.h>
#include <string.h>
#include "me3k/ui.h"
#include "me3k/util.h"

void Wizard_NumToDigits(int val, int dec, int w)
{
	uint8_t n;
	int v = val;
	uint8_t d[8] = {0};
	n = 5;
	d[0] = v / 10000 + '0';
	d[1] = v % 10000 / 1000 + '0';
	d[2] = v % 1000 / 100 + '0';
	d[3] = v % 100 / 10 + '0';
	d[4] = v % 10 + '0';
	if (dec == 2) {
		if (d[0] == '0') {
			n--;
			if (d[1] == '0') {
				n--;
				if (d[2] == '0') {
					n--;
					if (d[3] == '0') {
						n--;
						if (d[4] == '0') {
							if (w == 4) {
								g_wizNumText[0] = '0';
								g_wizNumText[1] = '0';
								g_wizNumText[2] = '.';
								g_wizNumText[3] = '0';
								g_wizNumText[4] = '0';
								g_wizNumText[5] = 0;
								g_wizNumText[6] = 0;
							} else {
								g_wizNumText[0] = '0';
								g_wizNumText[1] = '.';
								g_wizNumText[2] = '0';
								g_wizNumText[3] = '0';
								g_wizNumText[4] = 0;
								g_wizNumText[5] = 0;
								g_wizNumText[6] = 0;
							}
						} else {
							if (w == 4) {
								g_wizNumText[0] = '0';
								g_wizNumText[1] = '0';
								g_wizNumText[2] = '.';
								g_wizNumText[3] = '0';
								MemCopy16(g_wizNumText + 4, d + 4, 1);
								g_wizNumText[5] = 0;
								g_wizNumText[6] = 0;
							} else {
								g_wizNumText[0] = '0';
								g_wizNumText[1] = '.';
								g_wizNumText[2] = '0';
								MemCopy16(g_wizNumText + 3, d + 4, 1);
								g_wizNumText[4] = 0;
								g_wizNumText[5] = 0;
								g_wizNumText[6] = 0;
							}
						}
					} else {
						if (w == 4) {
							g_wizNumText[0] = '0';
							g_wizNumText[1] = '0';
							g_wizNumText[2] = '.';
							MemCopy16(g_wizNumText + 3, d + 3, 2);
							g_wizNumText[5] = 0;
							g_wizNumText[6] = 0;
						} else {
							g_wizNumText[0] = '0';
							g_wizNumText[1] = '.';
							MemCopy16(g_wizNumText + 2, d + 3, 2);
							g_wizNumText[4] = 0;
							g_wizNumText[5] = 0;
							g_wizNumText[6] = 0;
						}
					}
				} else {
					if (w == 4) {
						MemFill(g_wizNumText, '0', 1);
						MemCopy16(g_wizNumText + 1, d + 2, 1);
						g_wizNumText[2] = '.';
						MemCopy16(g_wizNumText + 3, d + 3, 2);
						MemFill(g_wizNumText + 5, 0, 2);
					} else {
						MemCopy16(g_wizNumText, d + 2, 1);
						g_wizNumText[1] = '.';
						MemCopy16(g_wizNumText + 2, d + 3, 2);
						g_wizNumText[4] = 0;
						g_wizNumText[5] = 0;
						g_wizNumText[6] = 0;
					}
				}
			} else {
				MemCopy16(g_wizNumText, d + 1, 2);
				g_wizNumText[2] = '.';
				MemCopy16(g_wizNumText + 3, d + 3, 2);
				g_wizNumText[5] = 0;
				g_wizNumText[6] = 0;
			}
		} else {
			MemCopy16(g_wizNumText, d, 3);
			g_wizNumText[3] = '.';
			MemCopy16(g_wizNumText + 4, d + 3, 2);
			g_wizNumText[6] = 0;
		}
	} else {
		if (dec == 1) {
			if (d[0] == '0') {
				n--;
				if (d[1] == '0') {
					n--;
					if (d[2] == '0') {
						n--;
						if (d[3] == '0') {
							n--;
							if (d[4] == '0') {
								if (w == 4) {
									MemFill(g_wizNumText, '0', 3);
									MemFill(g_wizNumText + 3, '.', 1);
									MemFill(g_wizNumText + 4, '0', 1);
									MemFill(g_wizNumText + 5, 0, 2);
								}
								if (w == 3) {
									MemFill(g_wizNumText, '0', 2);
									MemFill(g_wizNumText + 2, '.', 1);
									MemFill(g_wizNumText + 3, '0', 1);
									MemFill(g_wizNumText + 4, 0, 3);
								} else {
									g_wizNumText[0] = '0';
									g_wizNumText[1] = '.';
									g_wizNumText[2] = '0';
									g_wizNumText[3] = 0;
									g_wizNumText[4] = 0;
									g_wizNumText[5] = 0;
									g_wizNumText[6] = 0;
								}
							} else {
								if (w == 4) {
									MemFill(g_wizNumText, '0', 3);
									MemFill(g_wizNumText + 3, '.', 1);
									MemCopy16(g_wizNumText + 4, d + 4, 1);
									MemFill(g_wizNumText + 5, 0, 2);
								} else {
									if (w == 3) {
										MemFill(g_wizNumText, '0', 2);
										MemFill(g_wizNumText + 2, '.', 1);
										MemCopy16(g_wizNumText + 3, d + 4, 1);
										MemFill(g_wizNumText + 4, 0, 3);
									} else {
										if (w == 2) {
											MemFill(g_wizNumText, '0', 1);
											MemFill(g_wizNumText + 1, '.', 1);
											MemCopy16(g_wizNumText + 2, d + 4, 1);
											MemFill(g_wizNumText + 3, 0, 4);
										} else {
											g_wizNumText[0] = '0';
											g_wizNumText[1] = '.';
											MemCopy16(g_wizNumText + 2, d + 4, 1);
											g_wizNumText[3] = 0;
											g_wizNumText[4] = 0;
											g_wizNumText[5] = 0;
											g_wizNumText[6] = 0;
										}
									}
								}
							}
						} else {
							if (w == 4) {
								MemFill(g_wizNumText, '0', 2);
								MemCopy16(g_wizNumText + 2, d + 3, 1);
								g_wizNumText[3] = '.';
								MemCopy16(g_wizNumText + 4, d + 4, 1);
								MemFill(g_wizNumText + 5, 0, 2);
							} else {
								if (w == 3) {
									MemFill(g_wizNumText, '0', 1);
									MemCopy16(g_wizNumText + 1, d + 3, 1);
									g_wizNumText[2] = '.';
									MemCopy16(g_wizNumText + 3, d + 4, 1);
									MemFill(g_wizNumText + 4, 0, 3);
								} else {
									MemCopy16(g_wizNumText, d + 3, 1);
									g_wizNumText[1] = '.';
									MemCopy16(g_wizNumText + 2, d + 4, 1);
									g_wizNumText[4] = 0;
									g_wizNumText[5] = 0;
									g_wizNumText[6] = 0;
								}
							}
						}
					} else {
						if (w == 4) {
							MemFill(g_wizNumText, '0', 1);
							MemCopy16(g_wizNumText + 1, d + 2, 2);
							g_wizNumText[3] = '.';
							MemCopy16(g_wizNumText + 4, d + 4, 1);
							MemFill(g_wizNumText + 5, 0, 2);
						} else {
							MemCopy16(g_wizNumText, d + 2, 2);
							g_wizNumText[2] = '.';
							MemCopy16(g_wizNumText + 3, d + 4, 1);
							MemFill(g_wizNumText + 4, 0, 3);
						}
					}
				} else {
					MemCopy16(g_wizNumText, d + 1, 3);
					g_wizNumText[3] = '.';
					MemCopy16(g_wizNumText + 4, d + 4, 1);
					g_wizNumText[5] = 0;
					g_wizNumText[6] = 0;
				}
			} else {
				MemCopy16(g_wizNumText, d, 4);
				g_wizNumText[4] = '.';
				MemCopy16(g_wizNumText + 5, d + 4, 1);
				g_wizNumText[6] = 0;
			}
		} else {
			if (d[0] == '0') {
				n--;
				if (d[1] == '0') {
					n--;
					if (d[2] == '0') {
						n--;
						if (d[3] == '0') {
							n--;
							if (d[4] == '0') {
								if (w == 4) {
									MemFill(g_wizNumText, '0', 4);
									MemFill(g_wizNumText + 4, 0, 3);
								} else {
									if (w == 3) {
										MemFill(g_wizNumText, '0', 3);
										MemFill(g_wizNumText + 3, 0, 4);
									} else {
										if (w == 2) {
											MemFill(g_wizNumText, '0', 2);
											MemFill(g_wizNumText + 2, 0, 5);
										} else {
											MemFill(g_wizNumText, '0', 1);
											MemFill(g_wizNumText + 1, 0, 6);
										}
									}
								}
							} else {
								if (w == 4) {
									MemFill(g_wizNumText, '0', 3);
									MemCopy16(g_wizNumText + 3, d + 4, 1);
									MemFill(g_wizNumText + 4, 0, 3);
								} else {
									if (w == 3) {
										MemFill(g_wizNumText, '0', 2);
										MemCopy16(g_wizNumText + 2, d + 4, 1);
										MemFill(g_wizNumText + 3, 0, 4);
									} else {
										if (w == 2) {
											MemFill(g_wizNumText, '0', 1);
											MemCopy16(g_wizNumText + 1, d + 4, 1);
											MemFill(g_wizNumText + 2, 0, 5);
										} else {
											MemCopy16(g_wizNumText, d + 4, 1);
											g_wizNumText[1] = 0;
											g_wizNumText[2] = 0;
											g_wizNumText[3] = 0;
											g_wizNumText[4] = 0;
											g_wizNumText[5] = 0;
											g_wizNumText[6] = 0;
										}
									}
								}
							}
						} else {
							if (w == 4) {
								g_wizNumText[0] = '0';
								g_wizNumText[1] = '0';
								MemCopy16(g_wizNumText + 2, d + 3, 2);
								g_wizNumText[4] = 0;
								g_wizNumText[5] = 0;
								g_wizNumText[6] = 0;
							} else {
								if (w == 3) {
									g_wizNumText[0] = '0';
									MemCopy16(g_wizNumText + 1, d + 3, 2);
									g_wizNumText[3] = 0;
									g_wizNumText[4] = 0;
									g_wizNumText[5] = 0;
									g_wizNumText[6] = 0;
								} else {
									MemCopy16(g_wizNumText, d + 3, 2);
									g_wizNumText[2] = 0;
									g_wizNumText[3] = 0;
									g_wizNumText[4] = 0;
									g_wizNumText[5] = 0;
									g_wizNumText[6] = 0;
								}
							}
						}
					} else {
						if (w == 4) {
							g_wizNumText[0] = '0';
							MemCopy16(g_wizNumText + 1, d + 2, 3);
							g_wizNumText[4] = 0;
							g_wizNumText[5] = 0;
							g_wizNumText[6] = 0;
						} else {
							MemCopy16(g_wizNumText, d + 2, 3);
							g_wizNumText[3] = 0;
							g_wizNumText[4] = 0;
							g_wizNumText[5] = 0;
							g_wizNumText[6] = 0;
						}
					}
				} else {
					MemCopy16(g_wizNumText, d + 1, 4);
					g_wizNumText[4] = 0;
					g_wizNumText[5] = 0;
					g_wizNumText[6] = 0;
				}
			} else {
				MemCopy16(g_wizNumText, d, 5);
				g_wizNumText[5] = 0;
				g_wizNumText[6] = 0;
			}
		}
	}
}
