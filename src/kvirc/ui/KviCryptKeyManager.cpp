//=============================================================================
//
//   File : KviCryptKeyManager.cpp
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

#ifdef COMPILE_CRYPT_SUPPORT
#include "KviCryptKeyManager.h"
#include "KviApplication.h"
#include "KviConfigurationFile.h"
#include "KviIrcConnection.h"
#include "KviIrcUserDataBase.h"
#include "KviLocale.h"
#include "KviModuleManager.h"
#include "KviWindow.h"
#include "kvi_out.h"

#include <QDialog>
#include <QFile>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QPushButton>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <functional>

#define KVI_CONFIGFILE_CRYPTKEYS "cryptkeys.kvc"

extern KVIRC_API KviModuleManager * g_pModuleManager;

KviCryptKeyManager::KviCryptKeyManager()
{
	load();
}

KviCryptKeyManager * KviCryptKeyManager::instance()
{
	static KviCryptKeyManager oManager;
	return &oManager;
}

bool KviCryptKeyManager::windowKey(KviWindow * pWnd, QString & szNetwork, QString & szTarget, QString & szMask)
{
	if(!pWnd || !(pWnd->isChannel() || pWnd->isQuery()))
		return false;
	KviIrcConnection * pConnection = pWnd->connection();
	if(!pConnection)
		return false;
	// The network name sent by the server (or the one of the server list)
	szNetwork = pConnection->currentNetworkName();
	szTarget = pWnd->target();
	szMask = QString();
	if(pWnd->isQuery() && pConnection->userDataBase())
	{
		KviIrcUserEntry * pUser = pConnection->userDataBase()->find(szTarget);
		if(pUser && pUser->hasUser() && pUser->hasHost() && (pUser->user() != "*") && (pUser->host() != "*"))
			szMask = QString("%1@%2").arg(pUser->user(), pUser->host());
		// if the user@host is not known (anymore) keep the one of the keys in use
		if(szMask.isEmpty() && pWnd->cryptSessionInfo())
			szMask = pWnd->cryptSessionInfo()->m_szMask;
	}
	return !szNetwork.isEmpty() && !szTarget.isEmpty();
}

int KviCryptKeyManager::indexOf(const QString & szNetwork, const QString & szTarget, const QString & szMask)
{
	// a query with a known user@host: look for that user@host first
	if(!szMask.isEmpty())
	{
		for(size_t i = 0; i < m_Entries.size(); i++)
		{
			if(KviQString::equalCI(m_Entries[i].szNetwork, szNetwork) && KviQString::equalCI(m_Entries[i].szMask, szMask))
				return (int)i;
		}
	}
	// then by name: an entry bound to another user@host never matches a known one
	for(size_t i = 0; i < m_Entries.size(); i++)
	{
		if(!KviQString::equalCI(m_Entries[i].szNetwork, szNetwork) || !KviQString::equalCI(m_Entries[i].szTarget, szTarget))
			continue;
		if(szMask.isEmpty() || m_Entries[i].szMask.isEmpty())
			return (int)i;
	}
	return -1;
}

bool KviCryptKeyManager::canRemember(KviWindow * pWnd)
{
	QString szNetwork, szTarget, szMask;
	return windowKey(pWnd, szNetwork, szTarget, szMask);
}

const KviCryptKeyManager::Entry * KviCryptKeyManager::find(KviWindow * pWnd)
{
	QString szNetwork, szTarget, szMask;
	if(!windowKey(pWnd, szNetwork, szTarget, szMask))
		return nullptr;
	int iIdx = indexOf(szNetwork, szTarget, szMask);
	return iIdx < 0 ? nullptr : &m_Entries[iIdx];
}

void KviCryptKeyManager::remember(KviWindow * pWnd, KviCryptSessionInfo * pInfo)
{
	QString szNetwork, szTarget, szMask;
	if(!pInfo || !windowKey(pWnd, szNetwork, szTarget, szMask))
		return;

	pInfo->m_szMask = szMask;

	Entry e;
	e.szNetwork = szNetwork;
	e.szTarget = szTarget;
	e.szMask = szMask;
	e.info = *pInfo;
	e.info.m_pEngine = nullptr;

	int iIdx = indexOf(szNetwork, szTarget, szMask);
	if(iIdx < 0)
		m_Entries.push_back(e);
	else
		m_Entries[iIdx] = e;
	save();
}

void KviCryptKeyManager::forget(KviWindow * pWnd)
{
	QString szNetwork, szTarget, szMask;
	if(!windowKey(pWnd, szNetwork, szTarget, szMask))
		return;
	int iIdx = indexOf(szNetwork, szTarget, szMask);
	if(iIdx < 0)
		return;
	m_Entries.erase(m_Entries.begin() + iIdx);
	save();
}

void KviCryptKeyManager::restore(KviWindow * pWnd)
{
	if(pWnd->cryptSessionInfo())
		return; // already has one
	const Entry * e = find(pWnd);
	if(!e)
		return;

	// Load the known encryption modules
	(void)g_pModuleManager->loadModulesByCaps("crypt");

	KviCryptSessionInfo * pInfo = KviCryptController::createSessionInfo(pWnd, e->info);
	if(!pInfo)
		return;
	pInfo->m_szMask = e->szMask;
	pWnd->setCryptSessionInfo(pInfo);
	pWnd->output(KVI_OUT_SYSTEMMESSAGE, __tr2qs("Encryption: using the saved keys for this window (engine %Q)"), &(pInfo->m_szEngineName));
}

void KviCryptKeyManager::load()
{
	QString szFileName;
	g_pApp->getLocalKvircDirectory(szFileName, KviApplication::Config, KVI_CONFIGFILE_CRYPTKEYS);
	if(!QFile::exists(szFileName))
		return;

	KviConfigurationFile cfg(szFileName, KviConfigurationFile::Read);
	int iCount = cfg.readIntEntry("Count", 0);
	for(int i = 0; i < iCount; i++)
	{
		cfg.setGroup(QString("Key%1").arg(i));
		Entry e;
		e.szNetwork = cfg.readEntry("Network");
		e.szTarget = cfg.readEntry("Target");
		e.szMask = cfg.readEntry("Mask");
		e.info.m_szEngineName = cfg.readEntry("Engine");
		e.info.m_bDoEncrypt = cfg.readBoolEntry("Encrypt", false);
		e.info.m_bDoDecrypt = cfg.readBoolEntry("Decrypt", false);
		e.info.m_szEncryptKey = cfg.readEntry("EncryptKey");
		e.info.m_szDecryptKey = cfg.readEntry("DecryptKey");
		e.info.m_bEncryptKeyIsHex = cfg.readBoolEntry("EncryptKeyIsHex", false);
		e.info.m_bDecryptKeyIsHex = cfg.readBoolEntry("DecryptKeyIsHex", false);
		if(e.szNetwork.isEmpty() || e.szTarget.isEmpty() || e.info.m_szEngineName.isEmpty())
			continue;
		m_Entries.push_back(e);
	}
}

void KviCryptKeyManager::save()
{
	QString szFileName;
	g_pApp->getLocalKvircDirectory(szFileName, KviApplication::Config, KVI_CONFIGFILE_CRYPTKEYS);

	// The keys are stored in clear text, so make sure that only the
	// user can read the file. QSaveFile keeps the permissions of an
	// existing file, so set them before writing anything into it.
	{
		QFile f(szFileName);
		if(!f.exists() && f.open(QIODevice::WriteOnly))
			f.close();
		f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
	}

	KviConfigurationFile cfg(szFileName, KviConfigurationFile::Write);
	cfg.clear();
	cfg.writeEntry("Count", (int)m_Entries.size());
	for(size_t i = 0; i < m_Entries.size(); i++)
	{
		const Entry & e = m_Entries[i];
		cfg.setGroup(QString("Key%1").arg(i));
		cfg.writeEntry("Network", e.szNetwork);
		cfg.writeEntry("Target", e.szTarget);
		if(!e.szMask.isEmpty())
			cfg.writeEntry("Mask", e.szMask);
		cfg.writeEntry("Engine", e.info.m_szEngineName);
		cfg.writeEntry("Encrypt", e.info.m_bDoEncrypt);
		cfg.writeEntry("Decrypt", e.info.m_bDoDecrypt);
		cfg.writeEntry("EncryptKey", e.info.m_szEncryptKey);
		cfg.writeEntry("DecryptKey", e.info.m_szDecryptKey);
		cfg.writeEntry("EncryptKeyIsHex", e.info.m_bEncryptKeyIsHex);
		cfg.writeEntry("DecryptKeyIsHex", e.info.m_bDecryptKeyIsHex);
	}
	cfg.sync();
	QFile::setPermissions(szFileName, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
}

void KviCryptKeyManager::showDialog(QWidget * pParent)
{
	QDialog dlg(pParent);
	dlg.setWindowTitle(__tr2qs("Saved Encryption Keys - KVIrc"));

	QVBoxLayout * pLayout = new QVBoxLayout(&dlg);

	QTreeWidget * pList = new QTreeWidget(&dlg);
	pList->setRootIsDecorated(false);
	pList->setSelectionMode(QAbstractItemView::ExtendedSelection);
	pList->setHeaderLabels(QStringList() << __tr2qs("Network") << __tr2qs("Channel/Query") << __tr2qs("User@Host") << __tr2qs("Engine"));
	pLayout->addWidget(pList);

	auto fill = [this, pList]() {
		pList->clear();
		for(size_t i = 0; i < m_Entries.size(); i++)
		{
			const Entry & e = m_Entries[i];
			QTreeWidgetItem * pItem = new QTreeWidgetItem(pList, QStringList() << e.szNetwork << e.szTarget << e.szMask << e.info.m_szEngineName);
			pItem->setData(0, Qt::UserRole, (int)i);
		}
	};
	fill();

	QHBoxLayout * pButtons = new QHBoxLayout;
	pLayout->addLayout(pButtons);

	QPushButton * pForget = new QPushButton(__tr2qs("Forget"), &dlg);
	pForget->setToolTip(__tr2qs("Remove the selected keys from the disk. Windows that use them keep them until they are closed."));
	pForget->setEnabled(false);
	pButtons->addWidget(pForget);
	pButtons->addStretch(1);

	QPushButton * pClose = new QPushButton(__tr2qs("Close"), &dlg);
	pClose->setDefault(true);
	pButtons->addWidget(pClose);

	QObject::connect(pList, &QTreeWidget::itemSelectionChanged, [pList, pForget]() {
		pForget->setEnabled(!pList->selectedItems().isEmpty());
	});
	QObject::connect(pForget, &QPushButton::clicked, [this, pList, fill]() {
		// erase from the last one so that the other indexes stay valid
		std::vector<int> vIdx;
		for(auto & pItem : pList->selectedItems())
			vIdx.push_back(pItem->data(0, Qt::UserRole).toInt());
		std::sort(vIdx.begin(), vIdx.end(), std::greater<int>());
		for(int iIdx : vIdx)
		{
			if(iIdx >= 0 && iIdx < (int)m_Entries.size())
				m_Entries.erase(m_Entries.begin() + iIdx);
		}
		save();
		fill();
	});
	QObject::connect(pClose, &QPushButton::clicked, &dlg, &QDialog::accept);

	dlg.resize(600, 300);
	dlg.exec();
}

#endif //COMPILE_CRYPT_SUPPORT
