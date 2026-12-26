#include "model/tablemodel.h"
#include "ui/artwork.h"
#include "ui/mainwindow.h"
#include "worker/worker.h"

#include <QAbstractItemModelTester>
#include <QComboBox>
#include <QDir>
#include <QDragEnterEvent>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMimeData>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollBar>
#include <QTableView>
#include <QTemporaryDir>
#include <QTest>
#include <algorithm>

using namespace inspector;

namespace {

Result perform(const Task &task) {
    return execute(task, [](int) { return true; });
}

QByteArray readBytes(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return {};
    return file.readAll();
}

bool writeBytes(const QString &path, const QByteArray &bytes) {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
}

template <typename T> T *control(MainWindow &window, const char *name) {
    auto *widget = window.findChild<T *>(QString::fromLatin1(name));
    if (!widget) qFatal("Missing control: %s", name);
    return widget;
}

void capture(MainWindow &window, const QString &name) {
    const auto directory = qEnvironmentVariable("INSPECTOR_CAPTURE_DIR");
    if (directory.isEmpty()) return;
    QCoreApplication::processEvents();
    QVERIFY(window.grab().save(directory + "/" + name + ".png"));
}

} // namespace

class InspectorTests : public QObject {
    Q_OBJECT
    QTemporaryDir temp_;
    Data sample_;
private slots:
    void initTestCase() {
        QVERIFY(temp_.isValid());
        art::applyTheme();
        QVERIFY(!qApp->styleSheet().isEmpty());
        QVector<int> progress;
        const auto result = execute(Task(Operation::Sample), [&](int percent) {
            progress.append(percent);
            return true;
        });
        QVERIFY(result.data);
        sample_ = result.data;
        QCOMPARE(sample_->rowCount(),100000);
        QCOMPARE(sample_->columnCount(),4);
        QCOMPARE(progress.first(),0);
        QCOMPARE(progress.last(),100);
        QVERIFY(std::is_sorted(progress.cbegin(),progress.cend()));
        qInfo() << "Generate 100k (ms)" << result.elapsedMs;
    }

    void csvRoundTrip() {
        const auto path = temp_.filePath("输入.csv");
        QByteArray bytes = QByteArray::fromHex("efbbbf");
        bytes += "severity,name,message,extra\r\n"
                 "WARN,用户,\"slow, \"\"busy\"\"\r\nagain\",\r\n"
                 "info,test,\"plain\",42";
        QVERIFY(writeBytes(path,bytes));
        auto result = perform(Task(Operation::Load,path));
        QVERIFY2(result.data,qPrintable(result.error));
        const auto data = result.data;
        QCOMPARE(data->rowCount(),2);
        QCOMPARE(data->levelColumn,0);
        QCOMPARE(data->rows.at(0).at(2),QStringLiteral("slow, \"busy\"\r\nagain"));
        QCOMPARE(data->rows.at(0).at(1),QStringLiteral("用户"));
        QCOMPARE(data->rows.at(0).size(),4);
        Task csv(Operation::ExportCsv,temp_.filePath("output.csv"));
        csv.source = data;
        QVERIFY(perform(csv).error.isEmpty());
        auto again = perform(Task(Operation::Load,csv.path));
        QVERIFY(again.data);
        QCOMPARE(again.data->rows,data->rows);
        QCOMPARE(again.data->headers,data->headers);

        Task json(Operation::ExportJson,temp_.filePath("out.json"));
        json.source = data;
        json.selection = {false,{0}};
        QVERIFY(perform(json).error.isEmpty());
        const auto rows = QJsonDocument::fromJson(readBytes(json.path)).array();
        QCOMPARE(rows.size(),1);
        QCOMPARE(rows.first().toObject().value("message").toString(),data->rows.at(0).at(2));
    }

    void singleColumnEmptyValue() {
        const auto input = temp_.filePath("single.csv");
        QVERIFY(writeBytes(input,"name\n\"\"\nAda\n"));
        Task csv(Operation::ExportCsv,temp_.filePath("single-output.csv"));
        csv.source = perform(Task(Operation::Load,input)).data;
        QVERIFY(csv.source);
        QCOMPARE(csv.source->rowCount(),2);
        QVERIFY(perform(csv).error.isEmpty());
        const auto reloaded = perform(Task(Operation::Load,csv.path));
        QVERIFY(reloaded.data);
        QCOMPARE(reloaded.data->rows,csv.source->rows);
    }

    void csvBoundaryAndErrors() {
        const auto path=temp_.filePath("edge.csv");
        QByteArray bytes("value,value,\n\"");
        bytes += QByteArray(128*1024 - bytes.size() - 1,'x');
        bytes += "\"\"a\",b,c,d\n1,2";
        QVERIFY(writeBytes(path,bytes));
        const auto result=perform(Task(Operation::Load,path));
        QVERIFY2(result.data,qPrintable(result.error));
        QCOMPARE(result.data->headers,QStringList({"value","value (2)","Column 3","Column 4"}));
        QVERIFY(result.data->rows.first().first().endsWith("\"a"));
        QCOMPARE(result.data->rowCount(),2);
        for (const QByteArray &bad : {QByteArray(),QByteArray("header\n\"unfinished"),QByteArray("header\n\"invalid\"x")}) {
            QVERIFY(writeBytes(path,bad));
            const auto failure=perform(Task(Operation::Load,path));
            QVERIFY(!failure.error.isEmpty());
            QVERIFY(!failure.data);
        }
    }

    void logFormats() {
        const auto path=temp_.filePath("server.LOG");
        QVERIFY(writeBytes(path,"[2025-03-20 12:34:50.120] [WARN] [Worker] slow cache\n"
                                "2025-03-20T12:34:58Z ERROR Gateway: timeout\n"
                                "    at storage.cpp:123\nINFO Ready\n"));
        const auto log=perform(Task(Operation::Load,path));
        QVERIFY2(log.data,qPrintable(log.error));
        QCOMPARE(log.data->rowCount(),4);
        QCOMPARE(log.data->rows.at(0),QStringList({"2025-03-20 12:34:50.120","WARN","Worker","slow cache"}));
        QCOMPARE(log.data->rows.at(1),QStringList({"2025-03-20T12:34:58Z","ERROR","Gateway","timeout"}));
        QCOMPARE(log.data->rows.at(2).at(3),QStringLiteral("    at storage.cpp:123"));
        QCOMPARE(log.data->rows.at(3).at(3),QStringLiteral("Ready"));
        QVERIFY(writeBytes(path,"timestamp,level,module,message\nnow,INFO,Test,ok"));
        const auto delimited=perform(Task(Operation::Load,path));
        QVERIFY(delimited.data);
        QCOMPARE(delimited.data->rows.at(0).at(1),QStringLiteral("INFO"));
        QVERIFY(writeBytes(path,"2025-03-20 12:00:00,ERROR,Billing,\"bill, declined\"\n"
                                "2025-03-20 12:01:00,INFO,Billing,recovered\n"));
        const auto bare=perform(Task(Operation::Load,path));
        QVERIFY(bare.data);
        QCOMPARE(bare.data->rowCount(),2);
        QCOMPARE(bare.data->levelColumn,1);
        QCOMPARE(bare.data->rows.first().at(3),QStringLiteral("bill, declined"));
    }

    void filtersAndModel() {
        Task filter(Operation::Filter);
        filter.source=sample_;
        filter.filter.text="TIMEOUT";
        filter.filter.level="error";
        const auto keywords=perform(filter);
        QVERIFY(keywords.error.isEmpty());
        QVERIFY(!keywords.selection.all);
        QVERIFY(keywords.selection.rows.size()>1000);
        QCOMPARE(keywords.selection.rows.first(),5);
        filter.filter.regex=true;
        filter.filter.text=R"(\btimeout\b)";
        const auto regex=perform(filter);
        QCOMPARE(regex.selection.rows,keywords.selection.rows);
        qInfo() << "Filter 100k keyword / regex (ms)" << keywords.elapsedMs << regex.elapsedMs;
        filter.filter.text="(";
        QVERIFY(!perform(filter).error.isEmpty());
        filter.filter.regex=false;
        filter.filter.text="timeout";
        filter.filter.column=2;
        QCOMPARE(perform(filter).selection.count(*sample_),0);
        TableModel model;
        QAbstractItemModelTester tester(&model,QAbstractItemModelTester::FailureReportingMode::QtTest);
        model.replace(sample_);
        QCOMPARE(model.rowCount(),100000);
        model.selectRows(keywords.selection);
        QCOMPARE(model.index(0,0).data().toString(),QStringLiteral("6"));
        QCOMPARE(model.index(0,2).data().toString(),QStringLiteral("ERROR"));
        QVERIFY(!(model.index(0,1).flags() & Qt::ItemIsEditable));
        model.selectRows({});
        QCOMPARE(model.rowCount(),100000);
    }

    void realFiles100k() {
        Task csv(Operation::ExportCsv,temp_.filePath("100k.csv"));
        csv.source=sample_;
        const auto output=perform(csv);
        QVERIFY2(output.error.isEmpty(),qPrintable(output.error));
        const auto loaded=perform(Task(Operation::Load,csv.path));
        QVERIFY2(loaded.data,qPrintable(loaded.error));
        QCOMPARE(loaded.data->rows,sample_->rows);
        const auto interrupted=execute(Task(Operation::Load,csv.path),[](int pct){ return pct<20; });
        QVERIFY(interrupted.cancelled && !interrupted.data);
        const auto path=temp_.filePath("100k.log");
        QFile log(path);
        QVERIFY(log.open(QIODevice::WriteOnly));
        for (const auto &fields : sample_->rows) {
            const auto line = QStringLiteral("%1 [%2] [%3] %4\n")
                .arg(fields.at(0),fields.at(1),fields.at(2),fields.at(3)).toUtf8();
            QCOMPARE(log.write(line),line.size());
        }
        log.close();
        const auto parsed=perform(Task(Operation::Load,path));
        QVERIFY2(parsed.data,qPrintable(parsed.error));
        QCOMPARE(parsed.data->rows,sample_->rows);
        Task json(Operation::ExportJson,temp_.filePath("100k.json"));
        json.source=sample_;
        const auto exported=perform(json);
        QVERIFY2(exported.error.isEmpty(),qPrintable(exported.error));
        QCOMPARE(QJsonDocument::fromJson(readBytes(json.path)).array().size(),100000);
        qInfo() << "Read 100k CSV / LOG (ms)" << loaded.elapsedMs << parsed.elapsedMs;
        qInfo() << "Export 100k CSV / JSON (ms)" << output.elapsedMs << exported.elapsedMs;
    }

    void cancellationIsAtomic() {
        const auto path=temp_.filePath("keep.csv");
        QVERIFY(writeBytes(path,"original"));
        for (const auto type : {Operation::Sample,Operation::Filter,Operation::ExportCsv,Operation::ExportJson}) {
            Task work(type,path);
            work.source=sample_;
            work.filter.text="error";
            const auto result=execute(work,[](int pct){ return pct<30; });
            QVERIFY(result.cancelled);
            QVERIFY(!result.data);
            QCOMPARE(readBytes(path),QByteArray("original"));
        }
        Worker job{Task(Operation::Sample)};
        connect(&job,&Worker::progressChanged,&job,[&job](int pct) {
            if (pct >= 10) job.cancel();
        },Qt::DirectConnection);
        job.start();
        QVERIFY(job.wait(10000));
        QVERIFY(job.result().cancelled);
    }

    void windowWorkflow() {
        MainWindow window;
        window.show();
        auto *generate=control<QPushButton>(window,"sampleButton");
        auto *cancel=control<QPushButton>(window,"cancelButton");
        auto *exportRows=control<QPushButton>(window,"exportButton");
        auto *scope=control<QComboBox>(window,"scope");
        auto *query=control<QLineEdit>(window,"query");
        auto *status=control<QLabel>(window,"status");
        auto *table=control<QTableView>(window,"table");
        auto *progress=control<QProgressBar>(window,"progress");
        auto *model=table->model();
        QVERIFY(!exportRows->isEnabled());
        capture(window,"empty");
        int ticks=0;
        QTimer timer;
        connect(&timer,&QTimer::timeout,this,[&]{++ticks;});
        timer.start(5);
        generate->click();
        QVERIFY(cancel->isVisible());
        QTRY_COMPARE_WITH_TIMEOUT(model->rowCount(),100000,10000);
        QVERIFY(ticks>0);
        timer.stop();
        QCOMPARE(progress->value(),100);
        QCOMPARE(control<QLabel>(window,"totalRows")->text(),QStringLiteral("100,000"));
        capture(window,"sample");

        // This measures offscreen scroll and paint cost, not display refresh rate.
        auto *scroll=table->verticalScrollBar();
        QVector<qint64> paintTimes;
        for (int i=1; i<=90; ++i) {
            QElapsedTimer elapsed;
            elapsed.start();
            scroll->setValue(i*35);
            QCoreApplication::processEvents();
            paintTimes.append(elapsed.nsecsElapsed());
        }
        std::sort(paintTimes.begin(),paintTimes.end());
        qInfo() << "Offscreen scroll p95 (ms)" << paintTimes.at(85)/1000000.0;
        scroll->setValue(0);
        scope->setCurrentText("ERROR");
        query->setText("auth");
        QTest::qWait(155);
        query->setText("timeout");
        QVERIFY(!exportRows->isEnabled());
        QTRY_VERIFY_WITH_TIMEOUT(exportRows->isEnabled(),8000);
        const int matches=model->rowCount();
        QVERIFY(matches>0 && matches<100000);
        QCOMPARE(model->index(0,0).data().toString(),QStringLiteral("6"));
        QCOMPARE(control<QLabel>(window,"filteredMatches")->text().remove(',').toInt(),matches);
        capture(window,"filtered");
        const auto output=temp_.filePath("filtered.json");
        window.exportFile(output);
        // The completion message must describe the exported snapshot, not the label.
        control<QLabel>(window,"filteredMatches")->setText("0");
        QTRY_VERIFY_WITH_TIMEOUT(status->text().startsWith("Exported"),8000);
        const QLocale numbers(QLocale::English,QLocale::UnitedStates);
        QCOMPARE(status->text(),QStringLiteral("Exported %1 rows to %2")
                 .arg(numbers.toString(matches),QDir::toNativeSeparators(output)));
        control<QLabel>(window,"filteredMatches")->setText(numbers.toString(matches));
        QCOMPARE(QJsonDocument::fromJson(readBytes(output)).array().size(),matches);

        control<QPushButton>(window,"regexButton")->click();
        query->setText("[");
        QTRY_VERIFY(status->text().startsWith("Invalid regex"));
        QVERIFY(!exportRows->isEnabled());
        QCOMPARE(model->rowCount(),matches);
        control<QPushButton>(window,"clearButton")->click();
        QTRY_COMPARE(model->rowCount(),100000);
        window.openFile(temp_.filePath("does-not-exist.log"));
        QTRY_VERIFY(generate->isEnabled());
        QCOMPARE(model->rowCount(),100000);
        generate->click();
        cancel->click();
        QTRY_VERIFY_WITH_TIMEOUT(!cancel->isVisible(),8000);
        QCOMPARE(status->text(),QStringLiteral("Cancelled"));
        QCOMPARE(model->rowCount(),100000);
        generate->click();
        window.close();
        QTRY_VERIFY_WITH_TIMEOUT(!window.isVisible(),8000);
    }

    void dragAndColumnFilter() {
        const auto path=temp_.filePath("products.csv");
        QVERIFY(writeBytes(path,"name,city\nParis,Berlin\nSam,Paris\n"));
        MainWindow window;
        window.show();
        QMimeData mime;
        mime.setUrls({QUrl::fromLocalFile(path)});
        QDragEnterEvent enter({50,50},Qt::CopyAction,&mime,Qt::LeftButton,Qt::NoModifier);
        QApplication::sendEvent(&window,&enter);
        QVERIFY(enter.isAccepted());
        QDropEvent drop(QPointF(50,50),Qt::CopyAction,&mime,Qt::LeftButton,Qt::NoModifier);
        QApplication::sendEvent(&window,&drop);
        QVERIFY(drop.isAccepted());
        auto *model=control<QTableView>(window,"table")->model();
        QTRY_COMPARE(model->rowCount(),2);
        auto *scope=control<QComboBox>(window,"scope");
        QCOMPARE(scope->currentText(),QStringLiteral("All columns"));
        scope->setCurrentText("city");
        control<QLineEdit>(window,"query")->setText("paris");
        QTRY_COMPARE(model->rowCount(),1);
        QCOMPARE(model->index(0,1).data().toString(),QStringLiteral("Sam"));
        control<QLineEdit>(window,"query")->setText("not found");
        QTRY_COMPARE(model->rowCount(),0);
        QVERIFY(!control<QPushButton>(window,"exportButton")->isEnabled());
    }

    void supersededFilterAndReload() {
        MainWindow window;
        window.show();
        auto *model=control<QTableView>(window,"table")->model();
        auto *sample=control<QPushButton>(window,"sampleButton");
        auto *query=control<QLineEdit>(window,"query");
        auto *progress=control<QProgressBar>(window,"progress");
        auto *exportRows=control<QPushButton>(window,"exportButton");
        sample->click();
        QTRY_COMPARE_WITH_TIMEOUT(model->rowCount(),100000,10000);
        bool replaced=false;
        const auto connection=connect(progress,&QProgressBar::valueChanged,&window,[&](int pct) {
            if (replaced || pct<2 || pct>=100) return;
            replaced=true;
            query->setText("validation failed");
            query->setText("upstream timeout");
            QVERIFY(!exportRows->isEnabled());
        });
        control<QPushButton>(window,"regexButton")->click();
        query->setText(".*");
        QTRY_VERIFY_WITH_TIMEOUT(replaced && exportRows->isEnabled(),8000);
        disconnect(connection);
        const int matched=model->rowCount();
        QVERIFY(matched>0 && matched<100000);
        for (int i=0; i<matched; ++i)
            QVERIFY(model->index(i,4).data().toString().contains("upstream timeout"));
        sample->click();
        QCOMPARE(model->rowCount(),matched);
        QTRY_COMPARE_WITH_TIMEOUT(model->rowCount(),100000,10000);
        QVERIFY(query->text().isEmpty());
        QVERIFY(exportRows->isEnabled());
    }
};

QTEST_MAIN(InspectorTests)
#include "inspector_tests.moc"
