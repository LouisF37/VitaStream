/*
 * This file is part of VitaStream.
 *
 * VitaStream is free software; you can redistribute it and/or modify
 * it under the terms of the GNU Affero General Public License as published by
 * the Free Software Foundation, version 3 of the License.
 *
 * The first start of VitaStream on a Vita that has VitaMoon: its paired PCs, its
 * settings, its favourites and its sessions are copied. VitaMoon's folder is only
 * read, and goes on working as it was.
 */
#ifndef IMPORT_H
#define IMPORT_H

/* Copies VitaMoon's folder into VitaStream's (both without a slash at the end) when
 * the new one has no settings file yet. The settings are copied last: a start cut
 * short does it again. Returns how many files were copied, 0 when there was nothing
 * to do, -1 when the settings could not be copied. */
int import_vitamoon(const char *from, const char *to);

#endif // IMPORT_H
