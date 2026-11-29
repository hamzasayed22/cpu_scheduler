#include "MainWindow.h"

#include "../algorithms/PriorityPreemptive.h"
#include "../algorithms/PriorityRoundRobin.h"

#include <QHeaderView>
#include <QMessageBox>
#include <QGroupBox>
#include <QFont>
#include <QBrush>
#include <QColor>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent) {

    setupUI();
}

void MainWindow::setupUI() {

    setWindowTitle("CPU Scheduling Simulator");

    resize(950, 750);

    QWidget *centralWidget = new QWidget(this);

    QVBoxLayout *mainLayout = new QVBoxLayout(centralWidget);

    // Title.
    QLabel *title = new QLabel("CPU Scheduling Simulator");

    title->setAlignment(Qt::AlignCenter);

    title->setStyleSheet(
        "font-size: 25px;"
        "font-weight: bold;"
        "padding: 12px;"
    );

    mainLayout->addWidget(title);

    // Algorithm selection.
    QLabel *algorithmLabel = new QLabel("Select Scheduling Algorithm:");

    algorithmBox = new QComboBox();

    algorithmBox->addItem("Priority Preemptive");
    algorithmBox->addItem("Priority Round Robin (Quantum = 2)");

    mainLayout->addWidget(algorithmLabel);
    mainLayout->addWidget(algorithmBox);

    // Input table.
    QLabel *inputLabel = new QLabel("Process Information");

    inputLabel->setStyleSheet(
        "font-size: 17px;"
        "font-weight: bold;"
    );

    mainLayout->addWidget(inputLabel);

    inputTable = new QTableWidget(3, 4);

    inputTable->setHorizontalHeaderLabels({
        "Process ID",
        "Arrival Time",
        "Burst Time",
        "Priority"
    });

    inputTable->horizontalHeader()->setSectionResizeMode(
        QHeaderView::Stretch
    );

    for (int i = 0; i < 3; i++) {

        inputTable->setItem(
            i, 0,
            new QTableWidgetItem(QString("P%1").arg(i + 1))
        );

        inputTable->setItem(i, 1, new QTableWidgetItem("0"));
        inputTable->setItem(i, 2, new QTableWidgetItem("1"));
        inputTable->setItem(i, 3, new QTableWidgetItem("1"));
    }

    mainLayout->addWidget(inputTable);

    // Buttons.
    QHBoxLayout *buttonLayout = new QHBoxLayout();

    addButton = new QPushButton("Add Process");
    removeButton = new QPushButton("Remove Process");
    calculateButton = new QPushButton("Calculate");
    clearButton = new QPushButton("Clear");

    buttonLayout->addWidget(addButton);
    buttonLayout->addWidget(removeButton);
    buttonLayout->addWidget(calculateButton);
    buttonLayout->addWidget(clearButton);

    mainLayout->addLayout(buttonLayout);

    // Gantt chart.
    QLabel *ganttTitle = new QLabel("Gantt Chart");

    ganttTitle->setStyleSheet(
        "font-size: 17px;"
        "font-weight: bold;"
    );

    mainLayout->addWidget(ganttTitle);

    ganttLabel = new QLabel("Run the algorithm to display the Gantt Chart.");

    ganttLabel->setAlignment(Qt::AlignCenter);

    ganttLabel->setWordWrap(true);

    ganttLabel->setMinimumHeight(80);

    ganttLabel->setStyleSheet(
        "background-color: #eeeeee;"
        "border: 1px solid #aaaaaa;"
        "padding: 15px;"
        "font-size: 14px;"
    );

    mainLayout->addWidget(ganttLabel);

    // Results table.
    QLabel *resultTitle = new QLabel("Scheduling Results");

    resultTitle->setStyleSheet(
        "font-size: 17px;"
        "font-weight: bold;"
    );

    mainLayout->addWidget(resultTitle);

    resultTable = new QTableWidget(0, 7);

    resultTable->setHorizontalHeaderLabels({
        "Process",
        "Arrival",
        "Burst",
        "Priority",
        "Completion",
        "Turnaround",
        "Waiting"
    });

    resultTable->horizontalHeader()->setSectionResizeMode(
        QHeaderView::Stretch
    );

    resultTable->setEditTriggers(
        QAbstractItemView::NoEditTriggers
    );

    mainLayout->addWidget(resultTable);

    // Average waiting time.
    averageLabel = new QLabel("Average Waiting Time: --");

    averageLabel->setAlignment(Qt::AlignCenter);

    averageLabel->setStyleSheet(
        "font-size: 18px;"
        "font-weight: bold;"
        "padding: 12px;"
    );

    mainLayout->addWidget(averageLabel);

    setCentralWidget(centralWidget);

    // Button connections.
    connect(addButton, &QPushButton::clicked,
            this, &MainWindow::addProcess);

    connect(removeButton, &QPushButton::clicked,
            this, &MainWindow::removeProcess);

    connect(calculateButton, &QPushButton::clicked,
            this, &MainWindow::calculate);

    connect(clearButton, &QPushButton::clicked,
            this, &MainWindow::clearAll);
}


// Add a new process.
void MainWindow::addProcess() {

    int row = inputTable->rowCount();

    inputTable->insertRow(row);

    inputTable->setItem(
        row, 0,
        new QTableWidgetItem(QString("P%1").arg(row + 1))
    );

    inputTable->setItem(row, 1, new QTableWidgetItem("0"));
    inputTable->setItem(row, 2, new QTableWidgetItem("1"));
    inputTable->setItem(row, 3, new QTableWidgetItem("1"));
}


// Remove selected process.
void MainWindow::removeProcess() {

    int row = inputTable->currentRow();

    if (row >= 0) {
        inputTable->removeRow(row);
    }
    else {
        QMessageBox::warning(
            this,
            "Warning",
            "Please select a process to remove."
        );
    }
}


// Read process information.
std::vector<Process> MainWindow::getProcesses() {

    std::vector<Process> processes;

    for (int i = 0; i < inputTable->rowCount(); i++) {

        bool arrivalOk, burstOk, priorityOk;

        QTableWidgetItem *arrivalItem = inputTable->item(i, 1);
        QTableWidgetItem *burstItem = inputTable->item(i, 2);
        QTableWidgetItem *priorityItem = inputTable->item(i, 3);

        if (!arrivalItem || !burstItem || !priorityItem) {
            throw std::invalid_argument("Missing process information.");
        }

        int arrival = arrivalItem->text().toInt(&arrivalOk);
        int burst = burstItem->text().toInt(&burstOk);
        int priority = priorityItem->text().toInt(&priorityOk);

        if (!arrivalOk || !burstOk || !priorityOk) {
            throw std::invalid_argument("Please enter valid integers.");
        }

        if (arrival < 0 || burst <= 0) {
            throw std::invalid_argument(
                "Arrival time must be non-negative and burst time must be positive."
            );
        }

        processes.emplace_back(
            i + 1,
            arrival,
            burst,
            priority
        );
    }

    return processes;
}


// Execute the selected algorithm.
void MainWindow::calculate() {

    try {

        std::vector<Process> processes = getProcesses();

        if (processes.empty()) {

            QMessageBox::warning(
                this,
                "Warning",
                "Please enter at least one process."
            );

            return;
        }

        SchedulerResult result;

        if (algorithmBox->currentIndex() == 0) {

            result = PriorityPreemptive::schedule(processes);
        }
        else {

            result = PriorityRoundRobin::schedule(processes);
        }

        displayResults(result);

    }
    catch (const std::exception& e) {

        QMessageBox::critical(
            this,
            "Input Error",
            e.what()
        );
    }
}


// Display scheduling results.
void MainWindow::displayResults(const SchedulerResult& result) {

    resultTable->setRowCount(0);

    for (const ProcessResult& p : result.processes) {

        int row = resultTable->rowCount();

        resultTable->insertRow(row);

        resultTable->setItem(
            row, 0,
            new QTableWidgetItem(QString("P%1").arg(p.processId))
        );

        resultTable->setItem(
            row, 1,
            new QTableWidgetItem(QString::number(p.arrivalTime))
        );

        resultTable->setItem(
            row, 2,
            new QTableWidgetItem(QString::number(p.burstTime))
        );

        resultTable->setItem(
            row, 3,
            new QTableWidgetItem(QString::number(p.priority))
        );

        resultTable->setItem(
            row, 4,
            new QTableWidgetItem(QString::number(p.completionTime))
        );

        resultTable->setItem(
            row, 5,
            new QTableWidgetItem(QString::number(p.turnaroundTime))
        );

        resultTable->setItem(
            row, 6,
            new QTableWidgetItem(QString::number(p.waitingTime))
        );
    }

    averageLabel->setText(
        QString("Average Waiting Time: %1")
            .arg(result.averageWaitingTime, 0, 'f', 2)
    );

    displayGanttChart(result.ganttChart);
}


// Display the Gantt chart.
void MainWindow::displayGanttChart(
    const std::vector<GanttSegment>& chart) {

    QString gantt = "";

    for (const GanttSegment& segment : chart) {

        QString processName;

        if (segment.processId == -1) {
            processName = "IDLE";
        }
        else {
            processName = QString("P%1").arg(segment.processId);
        }

        gantt += QString("|  %1  |")
                     .arg(processName);
    }

    gantt += "\n\n";

    if (!chart.empty()) {

        gantt += QString::number(chart.front().startTime);

        for (const GanttSegment& segment : chart) {

            gantt += QString("                 %1")
                         .arg(segment.endTime);
        }
    }

    ganttLabel->setText(gantt);
}


// Clear everything.
void MainWindow::clearAll() {

    inputTable->setRowCount(0);

    resultTable->setRowCount(0);

    ganttLabel->setText(
        "Run the algorithm to display the Gantt Chart."
    );

    averageLabel->setText(
        "Average Waiting Time: --"
    );
}