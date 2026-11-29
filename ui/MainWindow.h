#ifndef MAINWINDOW_H
#define MAINWINDOW_H
#include <QMainWindow>
#include <QTableWidget>
#include <QPushButton>
#include <QComboBox>
#include <QLabel>
#include <QVBoxLayout>

#include "../core/Process.h"
#include "../core/SchedulerResult.h"

class MainWindow : public QMainWindow {

    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

private:

    QComboBox *algorithmBox;

    QTableWidget *inputTable;
    QTableWidget *resultTable;

    QPushButton *addButton;
    QPushButton *removeButton;
    QPushButton *calculateButton;
    QPushButton *clearButton;

    QLabel *ganttLabel;
    QLabel *averageLabel;

    void setupUI();

    std::vector<Process> getProcesses();

    void addProcess();
    void removeProcess();
    void calculate();
    void clearAll();

    void displayResults(const SchedulerResult& result);
    void displayGanttChart(const std::vector<GanttSegment>& chart);

};

#endif