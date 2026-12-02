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
 * The Original Code is Copyright (C) 2010 Blender Foundation.
 * All rights reserved.
 */

/** \file ghost/intern/GHOST_SystemPathsUnix.cpp
 *  \ingroup GHOST
 */

#include "GHOST_SystemPathsUnix.h"

#include "GHOST_Debug.h"

// For timing

#include <sys/time.h>
#include <unistd.h>

#include <stdio.h>   /* for fprintf only */
#include <cstdlib>   /* for exit */

#include <pwd.h>     /* for get home without use getenv() */
#include <string>

#include <dirent.h>
#include <errno.h>
#include <sys/stat.h>
#include <sys/types.h>

using std::string;

#ifdef PREFIX
static const char *static_path = PREFIX "/share";
#else
static const char *static_path = NULL;
#endif

/* A Anastacio Engine usa ~/.config/anastacio-engine/<versao> para nao misturar preferencias, startup.blend e
 * arquivos recentes com a Range Engine original (~/.config/range/<versao>). Na primeira abertura, se a pasta
 * nova nao existe e a antiga existe, a antiga e COPIADA uma vez (a original nao e alterada). A copia vai para
 * "<nova>.migrando" e so vira "<nova>" no final, entao uma copia interrompida nao deixa pasta pela metade. */
static bool anastacio_is_dir(const string &path)
{
	struct stat st;
	return stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

static void anastacio_mkdir_p(const string &path)
{
	for (size_t i = 1; i <= path.size(); i++) {
		if (i == path.size() || path[i] == '/') {
			mkdir(path.substr(0, i).c_str(), 0755);
		}
	}
}

static void anastacio_remove_tree(const string &path)
{
	DIR *dir = opendir(path.c_str());
	if (dir) {
		struct dirent *entry;
		while ((entry = readdir(dir)) != NULL) {
			const string name = entry->d_name;
			if (name == "." || name == "..")
				continue;
			const string child = path + "/" + name;
			struct stat st;
			if (lstat(child.c_str(), &st) == 0 && S_ISDIR(st.st_mode))
				anastacio_remove_tree(child);
			else
				unlink(child.c_str());
		}
		closedir(dir);
	}
	rmdir(path.c_str());
}

static bool anastacio_copy_file(const string &from, const string &to)
{
	FILE *in = fopen(from.c_str(), "rb");
	if (!in)
		return false;
	FILE *out = fopen(to.c_str(), "wb");
	if (!out) {
		fclose(in);
		return false;
	}
	char buffer[65536];
	size_t n;
	bool ok = true;
	while ((n = fread(buffer, 1, sizeof(buffer), in)) > 0) {
		if (fwrite(buffer, 1, n, out) != n) {
			ok = false;
			break;
		}
	}
	if (ferror(in))
		ok = false;
	fclose(in);
	if (fclose(out) != 0)
		ok = false;
	return ok;
}

static bool anastacio_copy_tree(const string &from, const string &to)
{
	DIR *dir = opendir(from.c_str());
	if (!dir)
		return false;
	anastacio_mkdir_p(to);
	bool ok = true;
	struct dirent *entry;
	while (ok && (entry = readdir(dir)) != NULL) {
		const string name = entry->d_name;
		if (name == "." || name == "..")
			continue;
		const string src = from + "/" + name;
		const string dst = to + "/" + name;
		struct stat st;
		if (lstat(src.c_str(), &st) != 0)
			continue;
		if (S_ISDIR(st.st_mode))
			ok = anastacio_copy_tree(src, dst);
		else if (S_ISREG(st.st_mode))
			ok = anastacio_copy_file(src, dst);
		/* links simbolicos e arquivos especiais sao ignorados */
	}
	closedir(dir);
	return ok;
}

static void anastacio_migrate_user_dir(const string &old_dir, const string &new_dir)
{
	if (anastacio_is_dir(new_dir) || !anastacio_is_dir(old_dir))
		return; /* ja migrado, ou instalacao nova */

	const string temp_dir = new_dir + ".migrando";
	anastacio_remove_tree(temp_dir); /* sobra de uma tentativa interrompida */
	if (anastacio_copy_tree(old_dir, temp_dir) && rename(temp_dir.c_str(), new_dir.c_str()) == 0)
		return;
	anastacio_remove_tree(temp_dir); /* tenta de novo na proxima abertura */
}

GHOST_SystemPathsUnix::GHOST_SystemPathsUnix()
{
}

GHOST_SystemPathsUnix::~GHOST_SystemPathsUnix()
{
}

const GHOST_TUns8 *GHOST_SystemPathsUnix::getSystemDir(int, const char *versionstr) const
{
	/* no prefix assumes a portable build which only uses bundled scripts */
	if (static_path) {
		static string system_path = string(static_path) + "/range/" + versionstr;
		return (GHOST_TUns8 *)system_path.c_str();
	}

	return NULL;
}

const GHOST_TUns8 *GHOST_SystemPathsUnix::getUserDir(int version, const char *versionstr) const
{
	static string user_path = "";
	static int last_version = 0;

	/* in blender 2.64, we migrate to XDG. to ensure the copy previous settings
	 * operator works we give a different path depending on the requested version */
	if (version < 264) {
		if (user_path.empty() || last_version != version) {
			const char *home = getenv("HOME");

			last_version = version;

			if (home) {
				user_path = string(home) + "/.range/" + versionstr;
			}
			else {
				return NULL;
			}
		}
		return (GHOST_TUns8 *)user_path.c_str();
	}
	else {
		if (user_path.empty() || last_version != version) {
			const char *home = getenv("XDG_CONFIG_HOME");
			string base;

			last_version = version;

			if (home) {
				base = string(home);
			}
			else {
				home = getenv("HOME");

				if (home == NULL)
					home = getpwuid(getuid())->pw_dir;

				base = string(home) + "/.config";
			}

			user_path = base + "/anastacio-engine/" + versionstr;
			anastacio_migrate_user_dir(base + "/range/" + versionstr, user_path);
		}

		return (const GHOST_TUns8 *)user_path.c_str();
	}
}

const GHOST_TUns8 *GHOST_SystemPathsUnix::getBinaryDir() const
{
	return NULL;
}

void GHOST_SystemPathsUnix::addToSystemRecentFiles(const char * /*filename*/) const
{
	/* XXXXX TODO: Implementation for X11 if possible */

}
