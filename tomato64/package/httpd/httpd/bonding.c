/*
 * bonding.c
 *
 * Live bond state for Advanced > Bonding. For every bond device the kernel
 * has, the page gets the bonding driver's own report (/proc/net/bonding/<bond>)
 * as an escaped string and parses it itself: mode, per-member link and speed,
 * LACP actor/partner state and partner MAC are all in there.
 *
 *   bondstatus = [ { name: 'bond0', text: '...' }, ... ];
 *
 * Hooks into the rest of httpd: one row in aspapi[] and the include that
 * declares it. update.cgi?exec=bondstatus refreshes it.
 */

#include "tomato.h"
#include "bonding.h"

#include <stdio.h>
#include <string.h>

#define BOND_REPORT_MAX	(16 * 1024)

static void put_str(const char *s)
{
	web_puts("'");
	web_putj(s ? s : "");
	web_puts("'");
}

void asp_bondstatus(int argc, char **argv)
{
	char masters[256], path[64], *p, *bond, *text;
	FILE *f;
	size_t n;
	int first = 1;

	web_puts("\nbondstatus = [");

	if (f_read_string("/sys/class/net/bonding_masters", masters, sizeof(masters)) > 0 &&
	    (text = malloc(BOND_REPORT_MAX)) != NULL) {
		p = masters;
		while ((bond = strsep(&p, " \n")) != NULL) {
			if (!*bond || strlen(bond) > 15)
				continue;

			snprintf(path, sizeof(path), "/proc/net/bonding/%s", bond);
			n = 0;
			if ((f = fopen(path, "r")) != NULL) {
				n = fread(text, 1, BOND_REPORT_MAX - 1, f);
				fclose(f);
			}
			text[n] = 0;

			web_puts(first ? "\n\t{ name: " : ",\n\t{ name: ");
			put_str(bond);
			web_puts(", text: ");
			put_str(text);
			web_puts(" }");
			first = 0;
		}
		free(text);
	}

	web_puts("\n];\n");
}
