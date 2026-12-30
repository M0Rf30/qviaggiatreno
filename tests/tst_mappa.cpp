#include <QtTest>

#include <QApplication>
#include <QFile>
#include <QMouseEvent>
#include <QWheelEvent>

#include "mappa_core.h"
#include "mappa_tile.h"

namespace
{
const char* const catalogoCsv =
    "S00001,Città Alfà,45.0,9.0\n"
    "S00002,Beta,,\n"
    "riga non valida\n"
    "S00003,Gamma,41.5,12.5\n"
    "S00004,Città Alfà,45.0,9.0\n"
    "S00005,Delta,46.0,10.0\n"
    "S00006,Delta,46.5,10.5\n";

QByteArray json(const char* testo)
{
    return testo;
}

class MappaDiProva : public MappaTile
{
public:
    int clic = 0;
    QPoint ultimoClic;
    QPointF posizione(const Mappa::PuntoGeografico& punto) const {return proiezione(punto);}

protected:
    void puntoCliccato(const QPoint& punto) override {++clic; ultimoClic = punto;}
};

void inviaMouse(MappaTile& mappa, QEvent::Type tipo, const QPoint& punto)
{
    const Qt::MouseButtons pulsanti = tipo == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton;
    QMouseEvent evento(tipo, QPointF(punto), QPointF(punto), Qt::LeftButton, pulsanti, Qt::NoModifier);
    QApplication::sendEvent(&mappa, &evento);
}

void inviaRotella(MappaTile& mappa, const QPoint& punto, int delta)
{
    QWheelEvent evento(QPointF(punto), QPointF(punto), QPoint(), QPoint(0, delta),
                       Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(&mappa, &evento);
}
}

class TestMappa : public QObject
{
    Q_OBJECT

private slots:
    void catalogoSaltaRigheSenzaCoordinate()
    {
        const QList<Mappa::StazioneLocalizzata> catalogo = Mappa::leggiCatalogo(QString::fromUtf8(catalogoCsv));
        QCOMPARE(catalogo.size(), 5);
        QCOMPARE(catalogo.first().codice, QStringLiteral("S00001"));
        QCOMPARE(catalogo.first().nome, QStringLiteral("Città Alfà"));
        QCOMPARE(catalogo.first().posizione.lat, 45.0);
        QCOMPARE(catalogo.first().posizione.lon, 9.0);
    }

    void ricercaNomeIgnoraAccentiEMaiuscole()
    {
        const QList<Mappa::StazioneLocalizzata> catalogo = Mappa::leggiCatalogo(QString::fromUtf8(catalogoCsv));
        QCOMPARE(Mappa::confrontoNomi(QStringLiteral("CITTA'  ALFA")), Mappa::confrontoNomi(QStringLiteral("Città Alfà")));

        const auto trovata = Mappa::posizioneStazione(catalogo, QStringLiteral("citta alfa"));
        QVERIFY(trovata.has_value());
        QCOMPARE(trovata->lat, 45.0);
        QVERIFY(!Mappa::posizioneStazione(catalogo, QStringLiteral("Inesistente")).has_value());
    }

    void nomeConPiuPosizioniNonEUnico()
    {
        const QList<Mappa::StazioneLocalizzata> catalogo = Mappa::leggiCatalogo(QString::fromUtf8(catalogoCsv));
        QVERIFY(Mappa::posizioneStazione(catalogo, QStringLiteral("Delta")).has_value());
        QVERIFY(!Mappa::posizioneStazioneUnica(catalogo, QStringLiteral("Delta")).has_value());
        QVERIFY(Mappa::posizioneStazioneUnica(catalogo, QStringLiteral("Gamma")).has_value());
    }

    void stazioniCuneoBreilSonoVicinoAiBinari()
    {
        QFile file(QFINDTESTDATA("../src/dati/stations.csv"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto catalogo = Mappa::leggiCatalogo(QString::fromUtf8(file.readAll()));
        const QList<QPair<QString, Mappa::PuntoGeografico>> stazioni{
            {QStringLiteral("VIEVOLA"), {44.1125214, 7.5628813}},
            {QStringLiteral("TENDE"), {44.0900006, 7.5940819}},
            {QStringLiteral("LA BRIGUE"), {44.0625669, 7.6056235}},
            {QStringLiteral("ST.DALMAS DE TENDE"), {44.0558738, 7.5840056}},
            {QStringLiteral("FONTAN SAORGE"), {43.9967050, 7.5516056}},
            {QStringLiteral("BREIL SUR ROYA"), {43.9440529, 7.5163192}},
        };
        for (const auto& stazione : stazioni)
        {
            const auto posizione = Mappa::posizioneStazione(catalogo, stazione.first);
            QVERIFY(posizione.has_value());
            QVERIFY(Mappa::distanzaKm(*posizione, stazione.second) < 0.1);
        }
    }

    void clusterSiSeparanoAlloZoomAlto()
    {
        const QPointF a = Mappa::proiezioneMercatore({45.000, 9.000}, 16);
        const QPointF b = Mappa::proiezioneMercatore({45.010, 9.010}, 16);
        const QPointF lontano = Mappa::proiezioneMercatore({41.5, 12.5}, 16);
        const QList<Mappa::Gruppo> gruppi = Mappa::raggruppa({a, b, lontano});
        QCOMPARE(gruppi.size(), 3);
    }

    void clusterSiUnisconoAlloZoomBasso()
    {
        const QPointF a = Mappa::proiezioneMercatore({45.000, 9.000}, 6);
        const QPointF b = Mappa::proiezioneMercatore({45.010, 9.010}, 6);
        const QPointF lontano = Mappa::proiezioneMercatore({41.5, 12.5}, 6);
        const QList<Mappa::Gruppo> gruppi = Mappa::raggruppa({a, b, lontano});
        QCOMPARE(gruppi.size(), 2);
        int indiciTotali = 0;
        for (const Mappa::Gruppo& gruppo : gruppi)
            indiciTotali += gruppo.indici.size();
        QCOMPARE(indiciTotali, 3);
    }

    void percorsoFerroviarioUsaLonLat()
    {
        const QVector<Mappa::PuntoGeografico> percorso = Mappa::percorsoFerroviario(json(
            R"({"paths":[{"points":{"type":"LineString","coordinates":[[9.0,45.0],[9.1,45.1]]}}]})"));
        QCOMPARE(percorso.size(), 2);
        QCOMPARE(percorso.at(1).lat, 45.1);
        QCOMPARE(percorso.at(1).lon, 9.1);
    }

    void percorsoAssenteRicadeSullaLineaRetta()
    {
        const Mappa::PuntoGeografico da{45.0, 9.0};
        const Mappa::PuntoGeografico a{45.0, 10.0};
        QVERIFY(Mappa::percorsoFerroviario(json(R"({"message":"no connection"})")).isEmpty());
        QVERIFY(Mappa::percorsoFerroviario(json(R"({"paths":[]})")).isEmpty());
        QVERIFY(!Mappa::percorsoPlausibile({}, da, a));

        const QVector<Mappa::PuntoGeografico> diretto{da, a};
        QVERIFY(Mappa::percorsoPlausibile(diretto, da, a));

        const QVector<Mappa::PuntoGeografico> deviato{da, {47.0, 9.0}, {47.0, 10.0}, a};
        QVERIFY(!Mappa::percorsoPlausibile(deviato, da, a));
    }

    void riprovaSoloQuandoIlPrimoProfiloNonTrovaIlPercorso()
    {
        QVERIFY(Mappa::riprovaConQualsiasiBinario(false, 400, false, true));
        QVERIFY(Mappa::riprovaConQualsiasiBinario(false, 200, true, true));
        QVERIFY(!Mappa::riprovaConQualsiasiBinario(false, 200, true, false));
        QVERIFY(!Mappa::riprovaConQualsiasiBinario(false, 500, false, true));
        QVERIFY(!Mappa::riprovaConQualsiasiBinario(true, 400, false, true));
        QVERIFY(!Mappa::riprovaConQualsiasiBinario(true, 200, true, true));
    }

    void scartaPercorsiAgganciatiABinariLontani()
    {
        const Mappa::PuntoGeografico da{42.0804016, 13.8721323};
        const Mappa::PuntoGeografico a{42.0609847, 13.9073245};
        const QVector<Mappa::PuntoGeografico> sbagliato{{42.086382, 13.889496}, a};
        const QVector<Mappa::PuntoGeografico> corretto{{42.080389, 13.872141}, a};
        QVERIFY(!Mappa::estremiVicini(sbagliato, da, a));
        QVERIFY(!Mappa::estremiVicini({da, {42.086382, 13.889496}}, da, a));
        QVERIFY(Mappa::estremiVicini(corretto, da, a));
        QVERIFY(Mappa::estremiVicini({a, corretto.first()}, a, da));

        const Mappa::PuntoGeografico origine{0.0, 0.0};
        const Mappa::PuntoGeografico destinazione{0.0, 0.1};
        const double limite = 0.5 / 6371.0 * 180.0 / 3.14159265358979323846;
        const double entro = limite - 0.00000001;
        const double oltre = limite + 0.00000001;
        QVERIFY(Mappa::estremiVicini({{entro, 0.0}, {entro, 0.1}}, origine, destinazione));
        QVERIFY(!Mappa::estremiVicini({{oltre, 0.0}, destinazione}, origine, destinazione));
        QVERIFY(!Mappa::estremiVicini({origine, {oltre, 0.1}}, origine, destinazione));
    }

    void rotellaAccumulaGliScattiEConservaIlPunto()
    {
        MappaDiProva mappa;
        mappa.resize(800, 600);
        const QPoint punto(520, 200);
        const QPointF offset = QPointF(punto) - QPointF(mappa.width() / 2.0, mappa.height() / 2.0);
        const auto sotto = Mappa::proiezioneInversa(Mappa::proiezioneMercatore(mappa.centro(), mappa.zoom()) + offset,
                                                     mappa.zoom());
        inviaRotella(mappa, punto, 60);
        inviaRotella(mappa, punto, 60);
        QCOMPARE(mappa.zoom(), 6);
        inviaRotella(mappa, punto, -120);
        inviaRotella(mappa, punto, 120);
        QCOMPARE(mappa.zoom(), 6);
        inviaRotella(mappa, punto, 120);
        QCOMPARE(mappa.zoom(), 7);
        QVERIFY(QLineF(mappa.posizione(sotto), QPointF(punto)).length() < 0.01);
        inviaRotella(mappa, punto, -120);
        QCOMPARE(mappa.zoom(), 7);
        inviaRotella(mappa, punto, -120);
        QCOMPARE(mappa.zoom(), 6);
        mappa.impostaVista(mappa.centro(), MappaTile::zoomMassimo);
        inviaRotella(mappa, punto, 120);
        QCOMPARE(mappa.zoom(), MappaTile::zoomMassimo);
        inviaRotella(mappa, punto, -240);
        QCOMPARE(mappa.zoom(), MappaTile::zoomMassimo - 1);
    }

    void doppioClicIngrandisceSenzaAttivareLaStazione()
    {
        MappaDiProva mappa;
        mappa.resize(800, 600);
        const QPoint punto(520, 200);
        const QPointF offset = QPointF(punto) - QPointF(mappa.width() / 2.0, mappa.height() / 2.0);
        const auto sotto = Mappa::proiezioneInversa(Mappa::proiezioneMercatore(mappa.centro(), mappa.zoom()) + offset,
                                                     mappa.zoom());
        inviaMouse(mappa, QEvent::MouseButtonPress, punto);
        inviaMouse(mappa, QEvent::MouseButtonRelease, punto);
        inviaMouse(mappa, QEvent::MouseButtonDblClick, punto);
        inviaMouse(mappa, QEvent::MouseButtonRelease, punto);
        QCOMPARE(mappa.zoom(), 7);
        QVERIFY(QLineF(mappa.posizione(sotto), QPointF(punto)).length() < 0.01);
        QTest::qWait(QApplication::doubleClickInterval() + 50);
        QCOMPARE(mappa.clic, 0);

        inviaMouse(mappa, QEvent::MouseButtonPress, punto);
        inviaMouse(mappa, QEvent::MouseButtonRelease, punto);
        QTRY_COMPARE_WITH_TIMEOUT(mappa.clic, 1, QApplication::doubleClickInterval() + 250);
        QCOMPARE(mappa.ultimoClic, punto);

        inviaMouse(mappa, QEvent::MouseButtonPress, punto);
        inviaMouse(mappa, QEvent::MouseButtonRelease, punto);
        inviaRotella(mappa, punto, 120);
        QCOMPARE(mappa.clic, 2);

        mappa.impostaVista(mappa.centro(), MappaTile::zoomMassimo);
        inviaMouse(mappa, QEvent::MouseButtonDblClick, punto);
        QCOMPARE(mappa.zoom(), MappaTile::zoomMassimo);
    }
};

QTEST_MAIN(TestMappa)
#include "tst_mappa.moc"
