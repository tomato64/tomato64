/*
 *
 * Tomato Firmware
 * Copyright (C) 2006-2009 Jonathan Zarate
 *
 * Fixes/updates (C) 2018 - 2026 pedro
 * https://freshtomato.org/
 *
 */


#include "tomato.h"

#include <fcntl.h>
#include <errno.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <typedefs.h>
#include <sys/reboot.h>


void wi_uploadsplash(char *url, int len, char *boundary)
{
	char tmp[255];
	char *buf, *p;
	const char *error;
	int n, blen, total;

	check_id(url);

	tmp[0] = 0;
	buf = NULL;
	error = "Error reading file";

	if (!skip_header(&len))
		goto ERROR;

	if (!boundary || !*boundary) {
		error = "Invalid multipart boundary";
		goto ERROR;
	}

	if ((len < 64) || (len > (NVRAM_SPACE * 2))) {
		error = "Invalid file";
		goto ERROR;
	}

	if ((buf = malloc(len)) == NULL) {
		error = "Not enough memory";
		goto ERROR;
	}

	total = 0;
	while (total < len) {
		n = web_read(buf + total, len - total);
		if (n <= 0) {
			error = "Error reading file";
			goto ERROR;
		}
		total += n;
	}
	n = total;
	len = 0;

	/* ensure boundary trimming is safe */
	blen = strlen(boundary) + 6;
	if (n <= blen) {
		error = "Invalid file";
		goto ERROR;
	}
	n -= blen;

	syslog(LOG_INFO, "boundary %s, len %zu", boundary, strlen(boundary));

	if ((p = nvram_get("NC_DocumentRoot")) == NULL)
		p = "/tmp/splashd";

	snprintf(tmp, sizeof(tmp), "%s/splash.html", p);

	if (f_write(tmp, buf, n, 0, 0600) != n) {
		error = "Error writing temporary file";
		goto ERROR;
	}

	nvram_set_file("NC_SplashFile", tmp, 8192);
	nvram_commit();
	rboot = 1;

	error = NULL;

ERROR:
	free(buf);
	if (error != NULL)
		resmsg_set(error);

	web_eat(len);
}

void wo_uploadsplash(char *url)
{
	if (rboot) {
		redirect("/splashd.asp");
		exit(0);
	}
	else
		parse_asp("error.asp");
}
