/*
 * Copyright (C) 2025
 * Author : Masatoshi Sasai ,MEGATRADE corporation
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include "XWorld3DFastAlloc.h"

#include <QByteArray>
#include <QtGlobal>
#include <mutex>

#include <Standard.hxx>

#if defined(WORLD3D_USE_MIMALLOC)
	#include <mimalloc.h>
	#include <mimalloc-new-delete.h>
#elif defined(WORLD3D_USE_TBBMALLOC)
	#include <tbb/tbbmalloc_proxy.h>
	#if defined(_MSC_VER)
		#pragma comment(lib, "tbbmalloc_proxy.lib")
	#endif
#endif

namespace World3DFastAlloc {

namespace {

std::once_flag	s_initOnce;
QString			s_allocatorName;

void	InitializeImpl(void)
{
#if defined(WORLD3D_USE_MIMALLOC)
	// Tune mimalloc for burst allocations during STEP parsing
	mi_option_set(mi_option_eager_commit, 1);
	mi_option_set(mi_option_purge_delay, 200);

	// Route OCCT directly to the CRT heap (redirected to mimalloc) without zero-fill overhead
	qputenv("MMGT_OPT", "0");
	qputenv("MMGT_CLEAR", "0");
	qputenv("MMGT_REENTRANT", "1");
	s_allocatorName = QStringLiteral("mimalloc (MMGT_OPT=0, MMGT_CLEAR=0)");

#elif defined(WORLD3D_USE_TBBMALLOC)
	// Reference proxy log function so the linker retains tbbmalloc_proxy
	char **funcReplacementLog = nullptr;
	int status = TBB_malloc_replacement_log(&funcReplacementLog);
	qputenv("MMGT_OPT", "0");
	qputenv("MMGT_CLEAR", "0");
	qputenv("MMGT_REENTRANT", "1");
	s_allocatorName = (status == 0)
		? QStringLiteral("Intel oneTBB tbbmalloc_proxy (active, MMGT_OPT=0)")
		: QStringLiteral("Intel oneTBB tbbmalloc_proxy (partial/inactive, status=%1)").arg(status);

#else
	// Default out-of-the-box configuration: use OCCT internal pooled allocator unless user overrode MMGT_OPT
	if(!qEnvironmentVariableIsSet("MMGT_OPT")){
		qputenv("MMGT_OPT", "1");
	}
	if(!qEnvironmentVariableIsSet("MMGT_CLEAR")){
		qputenv("MMGT_CLEAR", "0");
	}
	if(!qEnvironmentVariableIsSet("MMGT_MMAP")){
		qputenv("MMGT_MMAP", "0");
	}
	if(!qEnvironmentVariableIsSet("MMGT_REENTRANT")){
		qputenv("MMGT_REENTRANT", "1");
	}
	s_allocatorName = QStringLiteral("OCCT MMGT (MMGT_OPT=%1, MMGT_CLEAR=%2)")
		.arg(QString::fromLatin1(qgetenv("MMGT_OPT")))
		.arg(QString::fromLatin1(qgetenv("MMGT_CLEAR")));
#endif
}

// Run early on DLL load before OCCT allocates its first memory block
struct AutoInitializer
{
	AutoInitializer(void)
	{
		Initialize();
	}
};

static AutoInitializer	s_autoInit;

} // namespace

void	Initialize(void)
{
	std::call_once(s_initOnce, InitializeImpl);
}

void	PurgeAfterLoad(void)
{
	Standard::Purge();
#if defined(WORLD3D_USE_MIMALLOC)
	mi_collect(false);
#endif
}

QString	ActiveAllocatorName(void)
{
	Initialize();
	return s_allocatorName;
}

} // namespace World3DFastAlloc