#ifndef APP_INFO_H
#define APP_INFO_H

/* Name and data folder of the app, as the code uses them. The package identity
 * (title ID, name under the LiveArea bubble, version) is set at the top of
 * CMakeLists.txt; docs/RELEASING.md lists both places. */

/* Shown in the top bar, the logs and the statistics files. */
#define APP_NAME "VitaStream"

/* Folder under ux0:data (or uma0:data) holding the settings, the pairing key,
 * the known PCs, the statistics and the logs; the PS5 engine has its own inside
 * (ps5/vita/include/app_paths.h). */
#define APP_DATA_DIR "vitastream"

/* VitaMoon's folder: copied on the first start, never written (src/import.h). */
#define APP_IMPORT_DATA_DIR "vitamoon"

/* Where the versions are published, and where the app says so. */
#define APP_REPOSITORY "LouisF37/VitaStream"

#endif // APP_INFO_H
