#include <QtTest>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include "parser_italo.h"

namespace
{
QJsonObject stazione(const QString& codice, const QString& nome, int ordine,
                     const QString& programmato, const QString& effettivo)
{
    return {{"LocationCode", codice}, {"LocationDescription", nome}, {"StationNumber", ordine},
            {"EstimatedArrivalTime", programmato}, {"ActualArrivalTime", effettivo},
            {"ActualArrivalPlatform", QJsonValue::Null}};
}

QJsonObject rispostaItalo()
{
    QJsonObject partenza = stazione("RMT", "Roma Termini", 0, "01:00", "01:00");
    partenza.insert("EstimatedDepartureTime", "06:40");
    partenza.insert("ActualDepartureTime", "06:41");
    QJsonObject tiburtina = stazione("RTB", "Roma Tiburtina", 1, "06:45", "06:47");
    tiburtina.insert("ActualDepartureTime", "06:50");
    QJsonObject treno{
        {"TrainNumber", "9908"}, {"DepartureStation", "RMT"},
        {"DepartureStationDescription", "Roma Termini"}, {"DepartureDate", "06:40"},
        {"ArrivalStation", "TOP"}, {"ArrivalStationDescription", "Torino Porta Nuova"},
        {"ArrivalDate", "11:35"}, {"StazionePartenza", partenza},
        {"Distruption", QJsonObject{{"DelayAmount", 2}, {"Warning", false}, {"RunningState", 0}}},
        {"Leg", QJsonObject{{"ArrivalStationDescription", "Firenze"}, {"ActualArrivalTime", "08:19"}}},
        {"StazioniFerme", QJsonArray{tiburtina}},
        {"StazioniNonFerme", QJsonArray{stazione("SMN", "Firenze", 2, "08:17", "08:19"),
                                       stazione("TOP", "Torino Porta Nuova", 3, "11:35", "11:37")}}
    };
    return {{"IsEmpty", false}, {"LastUpdate", "07:40"}, {"TrainSchedule", treno}};
}

QByteArray json(const QJsonObject& oggetto)
{
    return QJsonDocument(oggetto).toJson(QJsonDocument::Compact);
}
}

class TestItalo : public QObject
{
    Q_OBJECT

private slots:
    void parsingInViaggio()
    {
        ParserItalo parser;
        QString errore;
        QVERIFY2(parser.analizza(json(rispostaItalo()), "9908", errore), qPrintable(errore));
        QCOMPARE(parser.aggiornamento(), "07:40");
        TrenoVT::DatiTreno treno;
        parser.aggiornaTreno(treno);
        QCOMPARE(treno.numeroTreno(), "Italo 9908");
        QCOMPARE(treno.statoTreno(), TrenoVT::TrenoInViaggio);
        QCOMPARE(treno.dato(TrenoVT::dtRitardoTransito), "2 minuti in ritardo");
        QCOMPARE(treno.dato(TrenoVT::dtUltimoRilevamento), "Roma Tiburtina");
        QCOMPARE(treno.dato(TrenoVT::dtOrarioTransito), "06:50");
        QVERIFY(treno.dato(TrenoVT::dtOrarioArrivo).isEmpty());
        QCOMPARE(treno.fermate().size(), 4);
        QVERIFY(treno.fermate().at(0)->oraArrivoProgrammata().isEmpty());
        QVERIFY(treno.fermate().at(1)->effettuata());
        QVERIFY(!treno.fermate().at(2)->effettuata());
        QCOMPARE(treno.fermate().at(2)->oraArrivoStimata(), "08:19");
        QVERIFY(treno.fermate().at(2)->oraArrivoReale().isEmpty());
        QVERIFY(treno.fermate().at(2)->binarioReale().isEmpty());
        //Un secondo aggiornamento sostituisce le fermate, senza duplicarle.
        parser.aggiornaTreno(treno);
        QCOMPARE(treno.fermate().size(), 4);

        ListaVT::DatiTreno lista("9908");
        lista.impostaCodiceOrigine("origine da conservare");
        parser.aggiornaLista(lista);
        QCOMPARE(lista.numero(), "9908");
        QCOMPARE(lista.codiceOrigine(), "origine da conservare");
        QCOMPARE(lista.dato(ListaVT::dtCategoria), "Italo");
        QCOMPARE(lista.dato(ListaVT::dtOrigine), "Roma Termini");
        QCOMPARE(lista.dato(ListaVT::dtUltimaFermata), "Roma Tiburtina");
        QCOMPARE(lista.dato(ListaVT::dtOrarioFermataEffettivo), "06:47");
        QVERIFY(lista.dato(ListaVT::dtArrivoEffettivo).isEmpty());
    }

    void statiERitardi_data()
    {
        QTest::addColumn<QString>("caso");
        QTest::addColumn<int>("stato");
        QTest::addColumn<QString>("ritardo");
        QTest::newRow("non partito") << "non partito" << int(TrenoVT::TrenoNonPartito) << "2 minuti in ritardo";
        QTest::newRow("arrivato") << "arrivato" << int(TrenoVT::TrenoArrivato) << "2 minuti in ritardo";
        QTest::newRow("avviso") << "avviso" << int(TrenoVT::DatiSconosciuti)
                               << "Italo segnala dati di circolazione non aggiornati";
        QTest::newRow("in orario") << "in orario" << int(TrenoVT::TrenoInViaggio) << "in orario";
        QTest::newRow("anticipo") << "anticipo" << int(TrenoVT::TrenoInViaggio) << "1 minuto in anticipo";
    }

    void statiERitardi()
    {
        QFETCH(QString, caso);
        QFETCH(int, stato);
        QFETCH(QString, ritardo);
        QJsonObject radice = rispostaItalo();
        QJsonObject treno = radice.value("TrainSchedule").toObject();
        QJsonObject situazione = treno.value("Distruption").toObject();
        if (caso == "non partito")
        {
            QJsonObject partenza = treno.value("StazionePartenza").toObject();
            partenza.insert("ActualDepartureTime", "");
            treno.insert("StazionePartenza", partenza);
            QJsonArray future = treno.value("StazioniFerme").toArray();
            for (const QJsonValue& fermata : treno.value("StazioniNonFerme").toArray())
                future.append(fermata);
            treno.insert("StazioniNonFerme", future);
            treno.insert("StazioniFerme", QJsonArray{});
        }
        if (caso == "arrivato")
        {
            QJsonArray effettuate = treno.value("StazioniFerme").toArray();
            for (const QJsonValue& fermata : treno.value("StazioniNonFerme").toArray())
                effettuate.append(fermata);
            QJsonObject destinazione = effettuate.last().toObject();
            destinazione.insert("ActualDepartureTime", "01:00");
            effettuate.replace(effettuate.size() - 1, destinazione);
            treno.insert("StazioniFerme", effettuate);
            treno.insert("StazioniNonFerme", QJsonArray{});
        }
        if (caso == "avviso")
            situazione.insert("Warning", true);
        if (caso == "in orario")
            situazione.insert("DelayAmount", 0);
        if (caso == "anticipo")
            situazione.insert("DelayAmount", -1);
        treno.insert("Distruption", situazione);
        radice.insert("TrainSchedule", treno);
        ParserItalo parser;
        QString errore;
        QVERIFY2(parser.analizza(json(radice), "9908", errore), qPrintable(errore));
        ListaVT::DatiTreno lista("9908");
        parser.aggiornaLista(lista);
        QCOMPARE(int(lista.statoTreno()), stato);
        QCOMPARE(lista.dato(ListaVT::dtRitardoTransito), ritardo);
        if (caso == "arrivato")
        {
            QCOMPARE(lista.dato(ListaVT::dtArrivoEffettivo), "11:37");
            QCOMPARE(lista.dato(ListaVT::dtOrarioTransito), "11:37");
        }
        if (caso == "non partito")
            QVERIFY(lista.dato(ListaVT::dtPartenzaEffettiva).isEmpty());
        if (caso == "avviso")
        {
            TrenoVT::DatiTreno dettagli;
            parser.aggiornaTreno(dettagli);
            QVERIFY(!dettagli.dato(TrenoVT::dtProvvedimenti).isEmpty());
        }
    }

    void risposteErrate_data()
    {
        QTest::addColumn<QByteArray>("corpo");
        QTest::newRow("html") << QByteArray("<html>Errore</html>");
        QTest::newRow("array") << QByteArray("[]");
        QTest::newRow("json tronco") << QByteArray("{");
        QTest::newRow("IsEmpty mancante") << QByteArray("{}");
        QTest::newRow("schema errato") << QByteArray("{\"IsEmpty\":false}");
        QJsonObject radice = rispostaItalo();
        QJsonObject treno = radice.value("TrainSchedule").toObject();
        treno.insert("TrainNumber", "9912");
        radice.insert("TrainSchedule", treno);
        QTest::newRow("altro treno") << json(radice);
        treno.insert("TrainNumber", "9908");
        treno.insert("StazioniNonFerme", QJsonArray{QJsonObject{{"LocationCode", "TOP"}}});
        radice.insert("TrainSchedule", treno);
        QTest::newRow("fermata incompleta") << json(radice);
        radice = rispostaItalo();
        treno = radice.value("TrainSchedule").toObject();
        treno.insert("DepartureDate", "26:01");
        radice.insert("TrainSchedule", treno);
        QTest::newRow("orario non valido") << json(radice);
    }

    void risposteErrate()
    {
        QFETCH(QByteArray, corpo);
        ParserItalo parser;
        QString errore;
        QVERIFY(!parser.analizza(corpo, "9908", errore));
        QVERIFY(!errore.isEmpty());
    }

    void nonTrovato()
    {
        ParserItalo parser;
        QString errore;
        QVERIFY(parser.analizza("{\"IsEmpty\":true,\"LastUpdate\":null}", "9908", errore));
        ListaVT::DatiTreno treno("9908");
        treno.impostaDato(ListaVT::dtCategoria, "vecchio");
        parser.aggiornaLista(treno);
        QCOMPARE(treno.statoTreno(), TrenoVT::TrenoNonPrevisto);
        QVERIFY(treno.dato(ListaVT::dtCategoria).isEmpty());
    }
};

QTEST_MAIN(TestItalo)
#include "tst_italo.moc"
