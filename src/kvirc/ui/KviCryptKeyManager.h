#ifndef _KVI_CRYPTKEYMANAGER_H_
#define _KVI_CRYPTKEYMANAGER_H_
//=============================================================================
//
//   File : KviCryptKeyManager.h
//   Creation date : Tue Dec 15 2026
//
//   This file is part of the KVIrc IRC client distribution
//
//   This program is FREE software. You can redistribute it and/or
//   modify it under the terms of the GNU General Public License
//   as published by the Free Software Foundation; either version 2
//   of the License, or (at your option) any later version.
//
//   This program is distributed in the HOPE that it will be USEFUL,
//   but WITHOUT ANY WARRANTY; without even the implied warranty of
//   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
//   See the GNU General Public License for more details.
//
//   You should have received a copy of the GNU General Public License
//   along with this program. If not, write to the Free Software Foundation,
//   Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301, USA.
//
//=============================================================================

#include "kvi_settings.h"

#if defined(COMPILE_CRYPT_SUPPORT)
#include "KviCryptController.h"

#include <QString>

#include <vector>

class KviWindow;
class QWidget;

// Keeps the encryption engine and keys of channels and queries
// across part/join and restarts (in cryptkeys.kvc).
// Channels are identified by network and name, queries by network
// and the user@host of the remote user, so the keys follow a user
// that changes nickname and a nickname taken by someone else does
// not get them. The nickname is used only while the user@host is unknown.
class KVIRC_API KviCryptKeyManager
{
public:
	struct Entry
	{
		QString szNetwork;
		QString szTarget;
		QString szMask;           // user@host, queries only
		KviCryptSessionInfo info; // m_pEngine is always nullptr here
	};

	static KviCryptKeyManager * instance();

	// true if the keys of this window can be remembered (channels and queries)
	bool canRemember(KviWindow * pWnd);
	const Entry * find(KviWindow * pWnd);
	void remember(KviWindow * pWnd, KviCryptSessionInfo * pInfo);
	void forget(KviWindow * pWnd);
	// sets up the remembered engine and keys of pWnd, if any
	void restore(KviWindow * pWnd);
	// shows the list of remembered keys, where entries can be removed
	void showDialog(QWidget * pParent);

private:
	KviCryptKeyManager();
	bool windowKey(KviWindow * pWnd, QString & szNetwork, QString & szTarget, QString & szMask);
	int indexOf(const QString & szNetwork, const QString & szTarget, const QString & szMask);
	void load();
	void save();

	std::vector<Entry> m_Entries;
};

#endif //COMPILE_CRYPT_SUPPORT

#endif //!_KVI_CRYPTKEYMANAGER_H_
