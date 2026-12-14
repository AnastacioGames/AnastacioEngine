# ***** BEGIN GPL LICENSE BLOCK *****
#
# This program is free software; you can redistribute it and/or
# modify it under the terms of the GNU General Public License
# as published by the Free Software Foundation; either version 2
# of the License, or (at your option) any later version.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program; if not, write to the Free Software Foundation,
# Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301, USA.
#
# The Original Code is Copyright (C) 2006, Blender Foundation
# All rights reserved.
#
# The Original Code is: all of this file.
#
# Contributor(s): Jacques Beaurain.
#
# ***** END GPL LICENSE BLOCK *****

# message(STATUS "Configuring RangeRuntime")

setup_libdirs()

if(WIN32 AND NOT UNIX)
	string(SUBSTRING ${BLENDER_VERSION} 0 1 bver1)
	string(SUBSTRING ${BLENDER_VERSION} 2 1 bver2)
	string(SUBSTRING ${BLENDER_VERSION} 3 1 bver3)
	add_definitions(
		-DBLEN_VER_RC_STR=${BLENDER_VERSION}
		-DBLEN_VER_RC_1=${bver1}
		-DBLEN_VER_RC_2=${bver2}
		-DBLEN_VER_RC_3=${bver3}
		-DBLEN_VER_RC_4=0
	)

	add_executable(
			RangeRuntime ${EXETYPE}
			bad_level_call_stubs/stubs.c
			${CMAKE_SOURCE_DIR}/release/windows/icons/winblender.rc)
	target_compile_definitions(RangeRuntime PRIVATE BLENDER_PLAYER_EXECUTABLE)
	set_target_properties(RangeRuntime PROPERTIES OUTPUT_NAME "AnastacioRuntime")
	WINDOWS_SIGN_TARGET(RangeRuntime)
	install(TARGETS RangeRuntime
			COMPONENT Blenderplayer
			DESTINATION ".")

	# OpenImageIO_Util pulls in boost::stacktrace's WinDbg backend, which hard-imports
	# dbgeng.dll (DebugCreate). That DLL's own SxS manifest requires an old VC9 CRT
	# assembly that clean Windows installs don't have, causing ERROR_SXS_CANT_GEN_ACTCTX
	# ("configuracao lado a lado incorreta") at process startup. Delay-load it so the
	# import is only resolved if a backtrace is actually captured.
	target_link_options(RangeRuntime PRIVATE "/DELAYLOAD:dbgeng.dll")
	target_link_libraries(RangeRuntime delayimp)

add_cc_flags_custom_test(RangeRuntime)

elseif(APPLE)
	add_executable(RangeRuntime ${EXETYPE} bad_level_call_stubs/stubs.c)
	# setup Info.plist
	execute_process(COMMAND date "+%Y-%m-%d" OUTPUT_VARIABLE BLENDER_DATE OUTPUT_STRIP_TRAILING_WHITESPACE)
	set(PLAYER_SOURCEDIR ${CMAKE_SOURCE_DIR}/release/darwin/blenderplayer.app)
	set(PLAYER_SOURCEINFO ${PLAYER_SOURCEDIR}/Contents/Info.plist)
	set_target_properties(RangeRuntime PROPERTIES
		MACOSX_BUNDLE_INFO_PLIST ${PLAYER_SOURCEINFO}
		MACOSX_BUNDLE_SHORT_VERSION_STRING "${BLENDER_VERSION}${BLENDER_VERSION_CHAR}"
		MACOSX_BUNDLE_LONG_VERSION_STRING "${BLENDER_VERSION}${BLENDER_VERSION_CHAR} ${BLENDER_DATE}")

else()
	add_executable(RangeRuntime bad_level_call_stubs/stubs.c)
	if(UNIX AND NOT APPLE AND NOT EMSCRIPTEN)
		# Keep the target name stable while shipping the desktop Linux player
		# under the same product name as Windows.
		set_target_properties(RangeRuntime PROPERTIES OUTPUT_NAME "AnastacioRuntime")
	endif()

	if(NOT WITH_INSTALL_PORTABLE)
		install(
			TARGETS RangeRuntime
			DESTINATION bin
		)
	else()
		install(
			TARGETS RangeRuntime
			DESTINATION "."
		)
	endif()

	if(NOT EMSCRIPTEN AND PYTHON_ROOT_DIR AND WITH_INSTALL_PORTABLE)
		# O Python isolado nao existe na maquina do jogador. Instale a biblioteca no
		# proprio pacote e use um RUNPATH relativo, nunca PYTHON_ROOT_DIR (um caminho
		# absoluto da maquina de build). O nome real e importante: o loader procura o
		# SONAME, por exemplo libpython3.11.so.1.0, e nao necessariamente o symlink .so.
		get_filename_component(_python_runtime_library "${PYTHON_LIBRARY}" REALPATH)
		get_filename_component(_python_runtime_library_name "${_python_runtime_library}" NAME)
		install(FILES "${_python_runtime_library}" DESTINATION "lib")
		add_custom_command(TARGET RangeRuntime POST_BUILD
			COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:RangeRuntime>/lib"
			COMMAND ${CMAKE_COMMAND} -E copy_if_different
				"${_python_runtime_library}"
				"$<TARGET_FILE_DIR:RangeRuntime>/lib/${_python_runtime_library_name}")

		#
		# Aqui DESTINATION "." + CMAKE_INSTALL_PREFIX=bin/ fazem o "install" apontar para o
		# MESMO caminho onde o binario acabou de ser linkado. O install gerado roda
		# file(RPATH_CHECK ... RPATH "<INSTALL_RPATH>") no arquivo ja existente antes de
		# copiar; se o RPATH atual do arquivo nao bater com o RPATH esperado, CMake APAGA
		# o arquivo achando que vai recopia-lo da origem -- mas origem e destino sao o
		# mesmo caminho, entao a copia seguinte falha com "cannot find" (o arquivo já foi
		# apagado). BUILD_RPATH e INSTALL_RPATH iguais fazem o RPATH esperado bater com o
		# que ja foi gravado no link, evitando essa autodestruicao. O lib/ tambem e
		# criado no diretorio de build, portanto o executavel pode ser testado antes
		# de gerar o tarball.
		set_target_properties(RangeRuntime PROPERTIES
			SKIP_BUILD_RPATH FALSE
			BUILD_RPATH "$ORIGIN/lib"
			INSTALL_RPATH "$ORIGIN/lib"
		)
		unset(_python_runtime_library_name)
		unset(_python_runtime_library)
	endif()
endif()

if(EMSCRIPTEN)
	# Empacota a stdlib do CPython wasm no filesystem virtual do RangeRuntime.
	# Escopado só a este target (nao ao CMAKE_EXE_LINKER_FLAGS global do preset)
	# porque as ferramentas geradoras nativas (datatoc/makesdna/makesrna) usam
	# -sNODERAWFS=1 para rodar via node durante o proprio build, e
	# --preload-file/--embed-file sao incompativeis com NODERAWFS.
	target_link_options(RangeRuntime PRIVATE
		"--preload-file=${PYTHON_ROOT_DIR}/lib/python311.zip@/usr/local/lib/python311.zip"
		"--preload-file=${PYTHON_ROOT_DIR}/lib/python3.11@/usr/local/lib/python3.11"
		# scripts/ do Blender (inclui scripts/bge, o modulo Python da BGE API) --
		# BKE_appdir_folder_id resolve BLENDER_SYSTEM_SCRIPTS para
		# "<bprogdir>/2.79/scripts" (get_path_local em appdir.c), e sob Emscripten
		# bprogdir e a raiz do MEMFS ("/"), entao empacotamos no mesmo caminho
		# relativo usado pelo layout de instalacao nativo (install/2.79/scripts).
		"--preload-file=${CMAKE_SOURCE_DIR}/release/scripts@/2.79/scripts"
		# Persistencia de save (bge.logic.saveGlobalDict/loadGlobalDict) via
		# IndexedDB: -lidbfs.js traz a lib IDBFS do Emscripten, o --pre-js
		# monta "/saves" e sincroniza do IndexedDB antes de main() rodar (ver
		# web_idbfs_prerun.js e pathGamePythonConfig() em KX_PythonInit.cpp).
		# FORCE_FILESYSTEM garante a API FS/IDBFS completa presente no runtime
		# mesmo que nenhum outro caminho de codigo already force sua inclusao.
		"-lidbfs.js"
		"-sFORCE_FILESYSTEM=1"
		# Sem isto o Emscripten transforma todo AUD_THROW do audaspace em abort(); o audaspace e compilado com
		# -fexceptions (extern/audaspace/CMakeLists.txt) para que o catch dos bindings Python funcione.
		"-fexceptions"
		"--pre-js=${CMAKE_CURRENT_SOURCE_DIR}/web_idbfs_prerun.js"
		# Answers the GL binding queries from a cache: each one stalls Firefox.
		"--pre-js=${CMAKE_CURRENT_SOURCE_DIR}/web_gl_state_cache.js"
	)

	# Regenera RangeRuntime.manifest.json a cada link: um manifesto velho (hashes dos
	# artefatos antigos) bloqueia o export Web com WEB-PKG-001. Roda no python do host.
	# No host Linux o PYTHON_EXECUTABLE fica NOTFOUND no build Emscripten; cai no python3 do sistema.
	set(_web_manifest_python ${PYTHON_EXECUTABLE})
	if(NOT _web_manifest_python)
		find_program(WEB_MANIFEST_PYTHON NAMES python3 python)
		set(_web_manifest_python ${WEB_MANIFEST_PYTHON})
	endif()
	if(_web_manifest_python)
		add_custom_command(TARGET RangeRuntime POST_BUILD
			COMMAND ${_web_manifest_python}
				${CMAKE_SOURCE_DIR}/../tools/web/make-runtime-manifest.py
				--runtime-dir $<TARGET_FILE_DIR:RangeRuntime>
			COMMENT "Gerando RangeRuntime.manifest.json"
			VERBATIM
		)
	else()
		message(WARNING "Python do host ausente: o manifesto do runtime Web nao sera regenerado no build")
	endif()
endif()

add_dependencies(RangeRuntime makesdna)

if(WITH_PLAYER)
	add_subdirectory(bad_level_call_stubs)
endif()

get_property(BLENDER_LINK_LIBS GLOBAL PROPERTY BLENDER_LINK_LIBS)

list(APPEND BLENDER_LINK_LIBS
	ge_player
	blenkernel_blc
)

if(WITH_AUDASPACE AND NOT WITH_SYSTEM_AUDASPACE)
	list(APPEND BLENDER_LINK_LIBS audaspace)
	# O modulo Python 'aud' nao e compilado no runtime Web (ver extern/audaspace/blender_config.cmake).
	if(NOT EMSCRIPTEN)
		list(APPEND BLENDER_LINK_LIBS audaspace-py)
	endif()
endif()

if(CMAKE_SYSTEM_NAME MATCHES "Linux")
	list(APPEND BLENDER_LINK_LIBS extern_binreloc)
endif()

# if(UNIX)
	# Sort libraries
	set(BLENDER_SORTED_LIBS
		ge_player
		ge_launcher
		ge_ketsji
		ge_converter
		ge_logic_bricks
		ge_device
		ge_rasterizer
		ge_rasterizer_opengl
		ge_expressions
		ge_common
		ge_scenegraph
		ge_msg_network
		ge_network
		extern_enet
		ge_logic_imgui
		ge_videotexture

		bf_editor_datafiles

		bf_rna
		bf_blenloader
		bf_modifiers
		bf_blenkernel
		bf_physics
		bf_depsgraph
		bf_physics
		bf_intern_rigidbody
		bf_blenloader
		ge_blender_routines
		bf_editor_datafiles
		ge_converter 
		ge_ketsji
		ge_physics_bullet
		ge_physics_dummy
		ge_logic_bricks 
		ge_rasterizer 
		ge_rasterizer_opengl
		ge_expressions
		ge_scenegraph
		bf_ikplugin
		bf_intern_itasc
		bf_intern_iksolver
		bf_intern_smoke
		bf_modifiers
		bf_nodes
		bf_gpu
		bf_imbuf
		bf_avi
		bf_python_ext
		bf_python_mathutils
		bf_python_bmesh
		bf_imbuf_cineon
		bf_imbuf_openexr
		bf_imbuf_openimageio
		bf_imbuf_dds
		bf_dna
		bf_blenfont
		bf_blentranslation
		bf_bmesh
		bf_blenlib
		blenkernel_blc

		bf_intern_string
		bf_intern_ghost
		bf_intern_clog
		bf_intern_rigidbody
		bf_intern_itasc
		bf_intern_iksolver
		bf_intern_smoke
		bf_intern_guardedalloc
		bf_intern_memutil
		bf_intern_utfconv
		bf_intern_mikktspace
		bf_intern_opencolorio
		bf_intern_glew_mx
		bf_intern_eigen
		bf_intern_libmv
		bf_intern_audaspace
		audaspace
		audaspace-py
		bf_intern_numaapi

		extern_bullet
		extern_binreloc
		extern_minilzo
		extern_recastnavigation
		extern_basisu
		extern_imgui
		extern_implot
		extern_rangetree
		extern_wcwidth
		extern_sdlew
	)

	if(EMSCRIPTEN)
		list(REMOVE_ITEM BLENDER_SORTED_LIBS audaspace-py)
	endif()

	if(NOT WITH_SYSTEM_GLOG)
		list(APPEND BLENDER_SORTED_LIBS extern_glog)
	endif()

	if(NOT WITH_SYSTEM_GFLAGS)
		list(APPEND BLENDER_SORTED_LIBS extern_gflags)
	endif()

	if(WITH_MOD_CLOTH_ELTOPO)
		list(APPEND BLENDER_SORTED_LIBS extern_eltopo)
	endif()

	if(NOT WITH_SYSTEM_GLEW)
		list(APPEND BLENDER_SORTED_LIBS ${BLENDER_GLEW_LIBRARIES})
	endif()

	if(WITH_LZMA)
		list(APPEND BLENDER_SORTED_LIBS extern_lzma)
	endif()

	if(WITH_LIBMV)
		list(APPEND BLENDER_SORTED_LIBS extern_ceres)
	endif()

	if(WITH_GHOST_XDND)
		list(APPEND BLENDER_SORTED_LIBS extern_xdnd)
	endif()

	if(WITH_CXX_GUARDEDALLOC)
		list(APPEND BLENDER_SORTED_LIBS bf_intern_guardedalloc_cpp)
	endif()

	if(WITH_INTERNATIONAL)
		list(APPEND BLENDER_SORTED_LIBS bf_intern_locale)
	endif()

	if(WITH_GAMEENGINE_DECKLINK)
		list(APPEND BLENDER_SORTED_LIBS bf_intern_decklink)
	endif()

	if(WITH_GAMEENGINE_BPPLAYER)
		list(APPEND BLENDER_SORTED_LIBS bf_intern_spindle)
	endif()

	if(WIN32)
		list(APPEND BLENDER_SORTED_LIBS bf_intern_gpudirect)
	endif()

	if(WITH_OPENSUBDIV)
		list(APPEND BLENDER_SORTED_LIBS bf_intern_opensubdiv)
	endif()

	if(WITH_OPENVDB)
		list(APPEND BLENDER_SORTED_LIBS bf_intern_openvdb)
	endif()

	if(WITH_ALEMBIC)
		list(APPEND BLENDER_SORTED_LIBS bf_alembic)
	endif()

	# bf_python registers the _cycles module (CCL_python_module_init).
	if(WITH_CYCLES)
		list(APPEND BLENDER_SORTED_LIBS bf_intern_cycles)
	endif()

	foreach(SORTLIB ${BLENDER_SORTED_LIBS})
		set(REMLIB ${SORTLIB})
		if(TARGET ${SORTLIB})
			foreach(SEARCHLIB ${BLENDER_LINK_LIBS})
				if(${SEARCHLIB} STREQUAL ${SORTLIB})
					set(REMLIB "")
				endif()
			endforeach()
		endif()
		if(REMLIB)
			# message(STATUS "Removing library ${REMLIB} from RangeRuntime linking because: not configured")
			list(APPEND REM_MSG ${REMLIB})
			list(REMOVE_ITEM BLENDER_SORTED_LIBS ${REMLIB})
		endif()
	endforeach()
	if(REM_MSG)
		list(SORT REM_MSG)
		message(STATUS "Player Skipping: (${REM_MSG})")
	endif()
	# On Linux the player links a subset of the full library graph, so the
	# hand-sorted order that works for the full "blender" target can leave
	# forward references unresolved under GNU ld's single-pass archive
	# scanning. --start-group/--end-group makes ld re-scan the group until
	# everything resolves, regardless of order.
	# With WITH_BLENDER the editor libraries come in as transitive deps after
	# the group, so every registered library goes in the group too.
	if(UNIX AND NOT APPLE)
		target_link_libraries(RangeRuntime -Wl,--start-group ${BLENDER_SORTED_LIBS} ${BLENDER_LINK_LIBS} -Wl,--end-group)
	else()
		target_link_libraries(RangeRuntime ${BLENDER_SORTED_LIBS})
	endif()

	unset(SEARCHLIB)
	unset(SORTLIB)
	unset(REMLIB)
	unset(REM_MSG)

# else()
# 	target_link_libraries(RangeRuntime ${BLENDER_LINK_LIBS})
# endif()

setup_liblinks(RangeRuntime)

# We put CLEW and CUEW here because OPENSUBDIV_LIBRARIES dpeends on them..
if(WITH_CYCLES OR WITH_COMPOSITOR OR WITH_OPENSUBDIV)
	target_link_libraries(RangeRuntime "extern_clew")
	if(WITH_CUDA_DYNLOAD)
		target_link_libraries(RangeRuntime "extern_cuew")
	else()
		target_link_libraries(RangeRuntime ${CUDA_CUDA_LIBRARY})
	endif()
endif()
