#pragma once

#include <QtCore/qglobal.h>

#ifndef BUILD_STATIC
# if defined(PLCACCESSBYLAN_LIB)
#  define PLCACCESSBYLAN_EXPORT Q_DECL_EXPORT
# else
#  define PLCACCESSBYLAN_EXPORT Q_DECL_IMPORT
# endif
#else
# define PLCACCESSBYLAN_EXPORT
#endif
