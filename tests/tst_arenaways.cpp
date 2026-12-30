#include <QtTest>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include "parser_arenaways.h"

namespace
{
//pagina Next.js con un solo chunk: il payload JSON viene codificato come stringa, come nel sito
QByteArray pagina(const QString& chunk)
{
    const QByteArray stringa = QJsonDocument(QJsonArray{chunk}).toJson(QJsonDocument::Compact);
    return "<script>self.__next_f.push([1," + stringa.mid(1, stringa.size() - 2) + "])</script>";
}

QString chunkTreno(const QString& numero, const QJsonObject& dati)
{
    const QJsonObject props{{"trainNumber", numero}, {"trainData", dati}};
    return "16:" + QString::fromUtf8(QJsonDocument(QJsonArray{props}).toJson(QJsonDocument::Compact));
}

QJsonObject arrivo(const QString& ora, int ritardo = 0, const QString& binario = QString())
{
    return {{"Time", ora}, {"Delay", ritardo}, {"Platform", binario}};
}

QJsonObject treno()
{
    const QJsonObject intestazione{{"LastCheck", QJsonObject{{"PlaceName", "Saluzzo"},
                                                              {"Time", "2024-05-10T08:12:00+02:00"},
                                                              {"Delay", 4}}}};
    const QJsonObject savigliano{{"PlaceName", "Savigliano"}, {"Departed", true},
                                 {"Departure", arrivo("2024-05-10T08:00:00+02:00", 0, "1")}};
    const QJsonObject saluzzo{{"PlaceName", "Saluzzo"}, {"Arrived", true}, {"Departed", false},
                              {"Arrival", arrivo("2024-05-10T08:10:00+02:00", 2, "2")},
                              {"Departure", arrivo("2024-05-10T08:11:00+02:00")}};
    const QJsonObject cuneo{{"PlaceName", "Cuneo"}, {"Arrived", false}, {"Departed", false},
                            {"Arrival", arrivo("2024-05-10T08:30:00+02:00")}};
    return {{"TrainHeader", intestazione}, {"Path", QJsonArray{savigliano, saluzzo, cuneo}}};
}
}

class TstArenaways : public QObject
{
    Q_OBJECT

private slots:
    void analizzaTrenoInViaggio()
    {
        ParserArenaways parser;
        QString errore;
        QVERIFY(parser.analizzaTreno(pagina(chunkTreno("2401", treno())), "2401", errore));
        QVERIFY(errore.isEmpty());
        QVERIFY(!parser.trenoNonPrevisto());

        TrenoVT::DatiTreno dati;
        parser.aggiornaTreno(dati);
        QCOMPARE(dati.statoTreno(), TrenoVT::TrenoInViaggio);
        QCOMPARE(dati.dato(TrenoVT::dtPartenza), QStringLiteral("Savigliano"));
        QCOMPARE(dati.dato(TrenoVT::dtArrivo), QStringLiteral("Cuneo"));
        QCOMPARE(dati.dato(TrenoVT::dtOrarioPartenzaProgrammato), QStringLiteral("08:00"));
        QCOMPARE(dati.dato(TrenoVT::dtOrarioArrivoProgrammato), QStringLiteral("08:30"));
        QCOMPARE(dati.dato(TrenoVT::dtRitardoTransito), QStringLiteral("4 minuti in ritardo"));
        QCOMPARE(dati.dato(TrenoVT::dtUltimoRilevamento), QStringLiteral("Saluzzo"));
        QCOMPARE(dati.dato(TrenoVT::dtOrarioTransito), QStringLiteral("08:12"));

        const QList<TrenoVT::Fermata*> fermate = dati.fermate();
        QCOMPARE(fermate.size(), 3);
        QCOMPARE(fermate.at(1)->nomeFermata(), QStringLiteral("Saluzzo"));
        QVERIFY(fermate.at(1)->effettuata());
        QCOMPARE(fermate.at(1)->oraArrivoProgrammata(), QStringLiteral("08:10"));
        QCOMPARE(fermate.at(1)->oraArrivoReale(), QStringLiteral("08:12"));
        QVERIFY(!fermate.at(2)->effettuata());
    }

    void trenoNonPrevisto()
    {
        ParserArenaways parser;
        QString errore;
        const QString chunk = "16:[{\"trainNumber\":\"2401\",\"trainData\":null}]";
        QVERIFY(parser.analizzaTreno(pagina(chunk), "2401", errore));
        QVERIFY(parser.trenoNonPrevisto());
    }

    void datiNonDisponibili()
    {
        ParserArenaways parser;
        QString errore;
        const QString chunk = "16:[{\"trainNumber\":\"2401\",\"unavailable\":true,\"trainData\":null}]";
        QVERIFY(!parser.analizzaTreno(pagina(chunk), "2401", errore));
        QVERIFY(!errore.isEmpty());
    }

    void trattaConTreni()
    {
        QStringList numeri;
        QString errore;
        const QString chunk = "1:{\"children\":\"Trains today\",\"items\":["
                              "{\"href\":\"/treno/2401\"},{\"href\":\"/treno/2401\"},{\"href\":\"/treno/2405\"},"
                              "{\"href\":\"/altro\"}]}";
        QVERIFY(ParserArenaways::analizzaTratta(pagina(chunk), numeri, errore));
        QCOMPARE(numeri, (QStringList{"2401", "2405"}));
    }

    void trattaSenzaTreni()
    {
        QStringList numeri{"9999"};
        QString errore;
        QVERIFY(ParserArenaways::analizzaTratta(pagina("1:{\"title\":\"No trains on this route\"}"), numeri, errore));
        QVERIFY(numeri.isEmpty());
    }

    void tratteSoloStazioniDellaLinea()
    {
        QVERIFY(!ParserArenaways::tratteStazione("S00610").isEmpty());
        QVERIFY(ParserArenaways::tratteStazione("S00000").isEmpty());
    }

    void rigaStazioneArrivoEPartenza()
    {
        ParserArenaways parser;
        QString errore;
        QVERIFY(parser.analizzaTreno(pagina(chunkTreno("2401", treno())), "2401", errore));

        StazioneVT::DatiTreno riga;
        //arrivo a Saluzzo: controparte l'origine Savigliano, con ritardo e binario
        QVERIFY(parser.rigaStazione("Saluzzo", true, riga));
        QCOMPARE(riga.numero(), QStringLiteral("2401"));
        QCOMPARE(riga.stazione(), QStringLiteral("Savigliano"));
        QCOMPARE(riga.orario(), QStringLiteral("08:10"));
        QCOMPARE(riga.ritardo(), QStringLiteral("2"));
        QCOMPARE(riga.binarioReale(), QStringLiteral("2"));

        //partenza da Saluzzo: controparte la destinazione Cuneo
        QVERIFY(parser.rigaStazione("Saluzzo", false, riga));
        QCOMPARE(riga.stazione(), QStringLiteral("Cuneo"));
        QCOMPARE(riga.orario(), QStringLiteral("08:11"));

        //non si arriva all'origine e non si riparte dalla destinazione
        QVERIFY(!parser.rigaStazione("Savigliano", true, riga));
        QVERIFY(!parser.rigaStazione("Cuneo", false, riga));
    }

    void unisciSostituisceLaCorsaArenaways()
    {
        ParserArenaways parser;
        QString errore;
        QVERIFY(parser.analizzaTreno(pagina(chunkTreno("2401", treno())), "2401", errore));
        StazioneVT::DatiTreno arenaways;
        QVERIFY(parser.rigaStazione("Saluzzo", true, arenaways));

        const qint64 ore810 = QDateTime::fromString("2024-05-10T08:10:00+02:00", Qt::ISODate).toMSecsSinceEpoch();
        const qint64 ore820 = QDateTime::fromString("2024-05-10T08:20:00+02:00", Qt::ISODate).toMSecsSinceEpoch();
        auto riga = [](const QString& numero, const QString& orario, qint64 millis, const QString& stazione)
        {
            StazioneVT::DatiTreno r;
            r.impostaCategoria(QStringLiteral("REG"));
            r.impostaNumero(numero);
            r.impostaOrario(orario);
            r.impostaOrarioMillis(millis);
            r.impostaStazione(stazione);
            return r;
        };
        //la stessa corsa viene sostituita, un'altra corsa resta
        const QList<StazioneVT::DatiTreno> vt{riga("2401", "08:10", ore810, "Savigliano"),
                                              riga("2405", "08:20", ore820, "Cuneo")};
        const QList<StazioneVT::DatiTreno> unito = ParserArenaways::unisci(vt, {arenaways});
        QCOMPARE(unito.size(), 2);
        QCOMPARE(unito.at(0).categoria(), QStringLiteral("Arenaways"));
        QCOMPARE(unito.at(1).numero(), QStringLiteral("2405"));
    }
};

QTEST_APPLESS_MAIN(TstArenaways)
#include "tst_arenaways.moc"
