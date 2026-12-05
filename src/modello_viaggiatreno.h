/***************************************************************************
 *   Copyright (C) 2010-2011 by fra74                                           *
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
 *   along with this program; if not, write to the                         *
 *   Free Software Foundation, Inc.,                                       *
 *   59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.             *
 ***************************************************************************/


#ifndef MODELLO_VIAGGIATRENO_H
#define MODELLO_VIAGGIATRENO_H

#include <QList>
#include <QMap>
#include <QString>
#include <memory>

namespace TrenoVT
{
enum StatoTreno {DatiSconosciuti, TrenoCancellato, TrenoNonPrevisto, TrenoNonPartito, TrenoInViaggio, TrenoArrivato};
enum Dati {dtPartenza, dtOrarioPartenzaProgrammato, dtOrarioPartenzaReale, dtBinarioPartenzaProgrammato, dtBinarioPartenzaReale,
           dtArrivo, dtOrarioArrivoProgrammato, dtOrarioArrivo, dtBinarioArrivoProgrammato, dtBinarioArrivoReale,
           dtOrarioTransito, dtRitardoTransito, dtUltimoRilevamento, dtProvvedimenti };

enum {colFermata = 0, colEffettuata, colBinarioProgrammato, colBinarioReale,
      colArrivoProgrammato, colArrivoStimato, colArrivoReale, colUltima=colArrivoReale};

enum {colLocalita = 0, colOrarioTransito, colRitardo};

class Fermata
{
public:
    Fermata();

    QString nomeFermata() const {return m_fermata;}
    QString binarioProgrammato() const {return m_binProgrammato;}
    QString binarioReale() const {return m_binReale;}
    QString oraArrivoProgrammata() const {return m_oraArrivoProgrammata;}
    QString oraArrivoStimata() const {return m_oraArrivoStimata;}
    QString oraArrivoReale() const {return m_oraArrivoReale;}
    bool effettuata() const {return m_effettuata;}
    bool soppressa() const {return m_soppressa;}

    void impostaNomeFermata(const QString& fermata) {m_fermata = fermata;}
    void impostaBinarioProgrammato(const QString& binarioProgrammato) {m_binProgrammato = binarioProgrammato;}
    void impostaBinarioReale(const QString& binarioReale) {m_binReale = binarioReale;}
    void impostaOraArrivoProgrammata(const QString& oraArrivoProgrammata) {m_oraArrivoProgrammata = oraArrivoProgrammata;}
    void impostaOraArrivoStimata(const QString& oraArrivoStimata) {m_oraArrivoStimata = oraArrivoStimata;}
    void impostaOraArrivoReale(const QString& oraArrivoReale) {m_oraArrivoReale = oraArrivoReale;}
    void impostaEffetuata(bool eff) {m_effettuata = eff;}
    void impostaSoppressa(bool sopp) {m_soppressa = sopp; m_effettuata = false;}

private:
    QString m_fermata;
    QString m_binProgrammato, m_binReale;
    QString m_oraArrivoProgrammata, m_oraArrivoStimata, m_oraArrivoReale;
    bool m_effettuata = false, m_soppressa = false;
};

class Transito
{
public:
    Transito();

    QString nomeLocalita() const {return m_localita;}
    QString orarioTransito() const {return m_orarioTransito;}
    int ritardo() const {return m_ritardo;}

    void impostaLocalita(const QString& localita) {m_localita = localita;}
    void impostaOrarioTransito(const QString& orarioTransito) {m_orarioTransito = orarioTransito;}
    void impostaRitardo(int ritardo) {m_ritardo = ritardo;}


private:
    QString m_localita;
    QString m_orarioTransito;
    int m_ritardo = 0;
};

class DatiTreno
{
public:
    DatiTreno() = default;

    void impostaStatoTreno(StatoTreno stato) {m_statoTreno = stato;}
    StatoTreno statoTreno() const {return m_statoTreno;}

    void inizializza();

    QString categoriaTreno() const {return m_categoria;}
    void impostaCategoriaTreno(const QString& cat) {m_categoria = cat;}

    QString numeroTreno() const {return m_numero; }
    void impostaNumeroTreno(const QString& numero) {m_numero = numero; }

    void impostaDato(Dati tipoDato, const QString& valore) {m_dati[tipoDato] = valore; }
    QString dato(Dati tipoDato) const {return m_dati[tipoDato]; }

    //le fermate sono condivise tra le copie di DatiTreno e vengono eliminate con l'ultima copia
    QList<Fermata*> fermate() const
    {
        QList<Fermata*> lista;
        lista.reserve(m_fermate.size());
        for (const std::shared_ptr<Fermata>& f : m_fermate)
            lista.append(f.get());
        return lista;
    }
    //prende possesso della fermata
    void aggiungiFermata(Fermata* f) {m_fermate.append(std::shared_ptr<Fermata>(f));}

private:
    StatoTreno m_statoTreno = DatiSconosciuti;
    //il numero treno contiene *anche* la categoria
    QString m_numero;
    QString m_categoria;
    QMap<int, QString> m_dati;
    QList<std::shared_ptr<Fermata>> m_fermate;

};
}

namespace ListaVT
{
enum Dati {dtCategoria, dtOrigine, dtDestinazione, dtUltimaFermata, dtOrarioFermataProgrammato, dtOrarioFermataEffettivo,
           dtUltimoRilevamento, dtOrarioTransito, dtRitardoTransito, dtPartenzaProgrammata, dtPartenzaEffettiva,
           dtArrivoProgrammato, dtArrivoEffettivo};

enum {rigaNumero = 0, rigaCategoria, rigaStato, rigaOrigine, rigaPartenzaProgrammata, rigaPartenzaEffettiva,
      rigaDestinazione, rigaArrivoProgrammato, rigaArrivoEffettivo, rigaUltimaFermata, rigaOrarioFermataProgrammato,
      rigaOrarioFermataEffettivo, rigaUltimoRilevamento, rigaOrarioTransito, rigaRitardoTransito,  rigaUltima = rigaRitardoTransito};

//questa classe memorizza i dati di ogni singolo treno della lista di treni
class DatiTreno
{
public:
    DatiTreno(const QString& numero);

    void cancella();
    //copia nella riga della lista i dati del treno (stato, orari, ultima fermata effettuata)
    void aggiornaDaTreno(const TrenoVT::DatiTreno& dati);

    void impostaDato(Dati tipoDato, const QString& valore) {m_dati[tipoDato] = valore; }
    QString dato(Dati tipoDato) const {return m_dati[tipoDato]; }

    TrenoVT::StatoTreno statoTreno() const {return m_stato;}
    void impostaStatoTreno(TrenoVT::StatoTreno stato) {m_stato = stato;}
    QString stringaStatoTreno() const;

    QString numero() const {return m_numero;}
    void impostaNumero(const QString& numero) {m_numero = numero;}

    QString codiceOrigine() const {return m_codice;}
    void impostaCodiceOrigine(const QString& codice) {m_codice = codice;}


private:
    QString m_numero, m_codice;
    QMap<Dati, QString> m_dati;

    TrenoVT::StatoTreno m_stato = TrenoVT::DatiSconosciuti;
};
}

#endif
