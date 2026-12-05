/***************************************************************************
 *   Copyright (C) 2008-2010 by fra74   *
 *   francesco.b74@gmail.com   *
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 *   This program is distributed in the hope that it will be useful,       *
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of        *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         *
 *   GNU General Public License for more details.                          *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program; if not, write to the                         *
 *   Free Software Foundation, Inc.,                                       *
 *   59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.             *
 ***************************************************************************/


#include <QApplication>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLibraryInfo>
#include <QLocale>
#include <QSettings>
#include <QTranslator>

#include "debug_rete.h"
#include "qviaggiatreno.h"

//le impostazioni erano salvate sotto l'organizzazione "fra74": se esistono solo quelle,
//le copia nella posizione attuale, senza spostarle, cosi' non si perdono al primo avvio
static void migraImpostazioniVecchie()
{
	QSettings vecchie(QSettings::IniFormat, QSettings::UserScope, "fra74", "QViaggiaTreno");
	QSettings nuove(QSettings::IniFormat, QSettings::UserScope, "qviaggiatreno", "QViaggiaTreno");
	const QString origine = vecchie.fileName();
	const QString destinazione = nuove.fileName();
	if (QFile::exists(destinazione) || !QFile::exists(origine))
		return;
	QDir().mkpath(QFileInfo(destinazione).absolutePath());
	QFile::copy(origine, destinazione);
}

int main(int argc, char *argv[])
{
	Q_INIT_RESOURCE(application);
	QApplication app(argc, argv);

	//le impostazioni vanno configurate prima di creare qualsiasi finestra
	QCoreApplication::setOrganizationName("qviaggiatreno");
	QCoreApplication::setApplicationName("QViaggiaTreno");
	QCoreApplication::setApplicationVersion(QString::fromUtf8(QVT_VERSION));
	QSettings::setDefaultFormat(QSettings::IniFormat);
	migraImpostazioniVecchie();

	QCommandLineParser parser;
	parser.setApplicationDescription("Client Qt per ViaggiaTreno");
	parser.addHelpOption();
	QCommandLineOption opzioneDebug(QStringList() << "d" << "debug",
		"Scrive su stderr ogni richiesta HTTP e la risposta grezza ricevuta.");
	parser.addOption(opzioneDebug);
	parser.process(app);
	NetworkAccessManagerDebug::abilita(parser.isSet(opzioneDebug));

	//traduzioni di Qt per la lingua di sistema, con ripiego sulla traduzione italiana inclusa
	QTranslator qTranslator;
	if (!qTranslator.load(QLocale(), "qtbase", "_", QLibraryInfo::path(QLibraryInfo::TranslationsPath)))
	{
		if (!qTranslator.load(":/traduzioni/qt_it.qm"))
			qWarning("Impossibile caricare le traduzioni di Qt");
	}
	app.installTranslator(&qTranslator);

	QViaggiaTreno mw;
	mw.show();
	return app.exec();
}
