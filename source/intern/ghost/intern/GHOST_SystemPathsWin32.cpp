/*
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software Foundation,
 * Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301, USA.
 *
 * The Original Code is Copyright (C) 2011 Blender Foundation.
 * All rights reserved.
 */

/** \file ghost/intern/GHOST_SystemPathsWin32.cpp
 *  \ingroup GHOST
 */


#include "GHOST_SystemPathsWin32.h"

#ifndef _WIN32_IE
#define _WIN32_IE 0x0501
#endif
#include <shlobj.h>
#include <shellapi.h>
#include <stdio.h>
#include <wchar.h>
#include "utfconv.h"

GHOST_SystemPathsWin32::GHOST_SystemPathsWin32()
{
}

GHOST_SystemPathsWin32::~GHOST_SystemPathsWin32()
{
}

const GHOST_TUns8 *GHOST_SystemPathsWin32::getSystemDir(int, const char *versionstr) const
{
	static char knownpath[MAX_PATH * 3 + 128] = {0}; /* 1 utf-16 might translante into 3 utf-8. 2 utf-16 translates into 4 utf-8*/
	wchar_t knownpath_16[MAX_PATH];

	HRESULT hResult = SHGetFolderPathW(NULL, CSIDL_COMMON_APPDATA, NULL, SHGFP_TYPE_CURRENT, knownpath_16);

	if (hResult == S_OK) {
		conv_utf_16_to_8(knownpath_16, knownpath, MAX_PATH * 3);
		strcat(knownpath, "\\RangeEngine\\Blender\\");
		strcat(knownpath, versionstr);
		return (GHOST_TUns8*)knownpath;
	}

	return NULL;
}

/* A Anastacio Engine usa %APPDATA%\AnastacioEngine\Blender\<versao> para nao misturar preferencias,
 * startup.blend e arquivos recentes com a Range Engine original (que usa %APPDATA%\RangeEngine).
 * Na primeira abertura, se a pasta nova ainda nao existe e a antiga existe, a antiga e COPIADA uma vez
 * (a original nao e alterada). Depois disso as duas engines ficam independentes. */
static void anastacio_migrate_user_dir(const wchar_t *appdata, const char *versionstr)
{
	wchar_t version_16[64] = {0};
	MultiByteToWideChar(CP_UTF8, 0, versionstr, -1, version_16, 63);

	wchar_t old_dir[MAX_PATH * 2], new_dir[MAX_PATH * 2], new_parent[MAX_PATH * 2];
	swprintf(old_dir, MAX_PATH * 2, L"%s\\RangeEngine\\Blender\\%s", appdata, version_16);
	swprintf(new_dir, MAX_PATH * 2, L"%s\\AnastacioEngine\\Blender\\%s", appdata, version_16);
	swprintf(new_parent, MAX_PATH * 2, L"%s\\AnastacioEngine\\Blender", appdata);

	if (GetFileAttributesW(new_dir) != INVALID_FILE_ATTRIBUTES)
		return; /* ja migrado (ou criado pelo usuario) */
	DWORD old_attr = GetFileAttributesW(old_dir);
	if (old_attr == INVALID_FILE_ATTRIBUTES || !(old_attr & FILE_ATTRIBUTE_DIRECTORY))
		return; /* nada para migrar: instalacao nova */

	SHCreateDirectoryExW(NULL, new_parent, NULL);

	/* SHFileOperation exige strings terminadas por dois NULs. */
	wchar_t from[MAX_PATH * 2 + 2] = {0};
	wchar_t to[MAX_PATH * 2 + 2] = {0};
	wcsncpy(from, old_dir, MAX_PATH * 2 - 1);
	wcsncpy(to, new_dir, MAX_PATH * 2 - 1);

	SHFILEOPSTRUCTW op = {0};
	op.wFunc = FO_COPY;
	op.pFrom = from;
	op.pTo = to;
	op.fFlags = FOF_SILENT | FOF_NOCONFIRMATION | FOF_NOERRORUI | FOF_NOCONFIRMMKDIR;
	if (SHFileOperationW(&op) != 0 || op.fAnyOperationsAborted) {
		/* Copia incompleta: remove o que ficou para tentar de novo na proxima abertura. */
		wchar_t partial[MAX_PATH * 2 + 2] = {0};
		wcsncpy(partial, new_dir, MAX_PATH * 2 - 1);
		SHFILEOPSTRUCTW del = {0};
		del.wFunc = FO_DELETE;
		del.pFrom = partial;
		del.fFlags = FOF_SILENT | FOF_NOCONFIRMATION | FOF_NOERRORUI;
		SHFileOperationW(&del);
	}
}

const GHOST_TUns8 *GHOST_SystemPathsWin32::getUserDir(int, const char *versionstr) const
{
	static char knownpath[MAX_PATH * 3 + 128] = {0};
	wchar_t knownpath_16[MAX_PATH];
	static bool migrated = false;

	HRESULT hResult = SHGetFolderPathW(NULL, CSIDL_APPDATA, NULL, SHGFP_TYPE_CURRENT, knownpath_16);

	if (hResult == S_OK) {
		if (!migrated) {
			migrated = true;
			anastacio_migrate_user_dir(knownpath_16, versionstr);
		}
		conv_utf_16_to_8(knownpath_16, knownpath, MAX_PATH * 3);
		strcat(knownpath, "\\AnastacioEngine\\Blender\\");
		strcat(knownpath, versionstr);
		return (GHOST_TUns8*)knownpath;
	}

	return NULL;
}

const GHOST_TUns8 *GHOST_SystemPathsWin32::getBinaryDir() const
{
	static char fullname[MAX_PATH * 3] = {0};
	wchar_t fullname_16[MAX_PATH * 3];

	if (GetModuleFileNameW(0, fullname_16, MAX_PATH)) {
		conv_utf_16_to_8(fullname_16, fullname, MAX_PATH * 3);
		return (GHOST_TUns8 *)fullname;
	}

	return NULL;
}

void GHOST_SystemPathsWin32::addToSystemRecentFiles(const char *filename) const
{
	/* SHARD_PATH resolves to SHARD_PATHA for non-UNICODE build */
	UTF16_ENCODE(filename);
	SHAddToRecentDocs(SHARD_PATHW, filename_16);
	UTF16_UN_ENCODE(filename);
}
