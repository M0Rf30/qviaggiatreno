/***************************************************************************
 *   Copyright (C) 2010 by fra74                                           *
 *   francesco.b74@gmail.com                                               *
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
 *   along with this program; if not, see <https://www.gnu.org/licenses/>. *
 ***************************************************************************/

#ifndef DIALOGO_NOMESTAZIONE_H
#define DIALOGO_NOMESTAZIONE_H

#include "ui_dlgnomestazione.h"

class DialogoNomeStazione: public QDialog, private Ui::dlgNomeStazione
{
public:
    DialogoNomeStazione(QWidget *parent, const QStringList& listaStazioni);

    //restituisce true se il checkBox per cercare tutte le stazioni che iniziano con il testo inserito è marcato
    bool cercaTutteStazioni();

    //restituisce il nome della stazione scelto
    QString nomeStazione();
};


#endif // DIALOGO_NOMESTAZIONE_H
