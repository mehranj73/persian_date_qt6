#include <QApplication>
#include <QDialog>
#include <QLineEdit>
#include <QPushButton>
#include <QLabel>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QDate>
#include <QMouseEvent>
#include <QGraphicsDropShadowEffect>

const QStringList jalaliMonths = {"فروردین","اردیبهشت","خرداد","تیر","مرداد","شهریور",
                                  "مهر","آبان","آذر","دی","بهمن","اسفند"};
const QStringList weekDays = {"ش","ی","د","س","چ","پ","ج"}; // Saturday -> Friday

QString toPersianNumber(int n){
    QString s = QString::number(n);
    for(int i=0;i<s.length();i++) s[i] = QChar(s[i].unicode() + 0x06F0 - '0');
    return s;
}

// --- Jalali Conversion ---
void gregorianToJalali(int gy,int gm,int gd,int &jy,int &jm,int &jd){
    int g_d_m[] = {0,31,59,90,120,151,181,212,243,273,304,334};
    int gy2 = gy - 1600;
    int gm2 = gm - 1;
    int gd2 = gd - 1;
    int g_day_no = 365*gy2 + (gy2+3)/4 - (gy2+99)/100 + (gy2+399)/400;
    g_day_no += g_d_m[gm2] + gd2;
    if(gm2>1 && ((gy%4==0 && gy%100!=0) || gy%400==0)) g_day_no++;

    int j_day_no = g_day_no - 79;
    int j_np = j_day_no / 12053;
    j_day_no %= 12053;
    jy = 979 + 33*j_np + 4*(j_day_no/1461);
    j_day_no %= 1461;
    if(j_day_no >= 366){ jy += (j_day_no-1)/365; j_day_no = (j_day_no-1)%365; }
    int j_month_lengths[] = {31,31,31,31,31,31,30,30,30,30,30,29};
    for(jm=0;jm<12;jm++){
        if(j_day_no < j_month_lengths[jm]) break;
        j_day_no -= j_month_lengths[jm];
    }
    jd = j_day_no + 1;
}

void jalaliToGregorian(int jy,int jm,int jd,int &gy,int &gm,int &gd){
    int j_month_lengths[] = {31,31,31,31,31,31,30,30,30,30,30,29};
    int j_day_no = 365*(jy-979) + ((jy-979)/33)*8 + (((jy-979)%33 +3)/4);
    for(int i=0;i<jm-1;i++) j_day_no += j_month_lengths[i];
    j_day_no += jd-1;

    int g_day_no = j_day_no + 79;
    int gy2 = 1600 + 400*(g_day_no/146097);
    g_day_no %= 146097;
    bool leap = true;
    if(g_day_no >= 36525){
        g_day_no--;
        gy2 += 100*(g_day_no/36524);
        g_day_no %= 36524;
        if(g_day_no>=365) g_day_no++; else leap=false;
    }
    gy2 += 4*(g_day_no/1461);
    g_day_no %= 1461;
    if(g_day_no>=366){ leap=false; g_day_no-=366; gy2 += g_day_no/365; g_day_no %=365; }
    static int g_month_lengths[12] = {31,28,31,30,31,30,31,31,30,31,30,31};
    if(leap) g_month_lengths[1]=29;
    int gm2;
    for(gm2=0;gm2<12;gm2++){
        if(g_day_no<g_month_lengths[gm2]) break;
        g_day_no -= g_month_lengths[gm2];
    }
    gd = g_day_no+1; gy=gy2; gm=gm2+1;
}

int jalaliWeekday(int jy,int jm,int jd){
    int gy, gm, gd;
    jalaliToGregorian(jy,jm,jd,gy,gm,gd);
    QDate g(gy,gm,gd);
    return g.dayOfWeek()%7; // 0=Saturday ... 6=Friday
}

int jalaliMonthDays(int month,int year){
    if(month<=6) return 31;
    if(month<=11) return 30;
    return (((year%33)%4==1 || (year%33)%4==2 || (year%33)%4==3)?30:29);
}

// --- Jalali Calendar ---
class JalaliCalendar : public QDialog {
    Q_OBJECT
public:
    JalaliCalendar(QWidget* parent=nullptr):QDialog(parent){
        setWindowFlags(Qt::Popup|Qt::FramelessWindowHint);
        setLayoutDirection(Qt::RightToLeft);
        setFixedSize(340,360);
        setStyleSheet("background:white; border-radius:12px;");

        QGraphicsDropShadowEffect* shadow = new QGraphicsDropShadowEffect(this);
        shadow->setBlurRadius(20);
        shadow->setOffset(0,4);
        setGraphicsEffect(shadow);

        QVBoxLayout* mainLayout = new QVBoxLayout(this);
        mainLayout->setContentsMargins(12,12,12,12);
        mainLayout->setSpacing(4);

        // Header
        QHBoxLayout* header = new QHBoxLayout();
        prevMonthBtn = new QPushButton("❮"); nextMonthBtn = new QPushButton("❯");
        prevMonthBtn->setFixedSize(28,28); nextMonthBtn->setFixedSize(28,28);
        prevMonthBtn->setStyleSheet(buttonStyle()); nextMonthBtn->setStyleSheet(buttonStyle());

        monthLabel = new QLabel(""); monthLabel->setAlignment(Qt::AlignCenter);
        monthLabel->setFixedHeight(28);
        monthLabel->setStyleSheet("font-weight:bold; font-size:13px; color:white; border-radius:6px; padding:4px;"
                                  "background: qlineargradient(x1:0,y1:0,x2:1,y2:0, stop:0 #FF7043, stop:1 #FF8A65);");
        header->addWidget(prevMonthBtn); header->addWidget(monthLabel); header->addWidget(nextMonthBtn);
        mainLayout->addLayout(header);

        // Grid
        gridWidget = new QWidget(this);
        gridLayout = new QGridLayout(gridWidget);
        gridLayout->setSpacing(4);
        mainLayout->addWidget(gridWidget);

        // Today button
        todayBtn = new QPushButton("امروز");
        todayBtn->setFixedHeight(28);
        todayBtn->setStyleSheet("QPushButton { background:#81C784; color:white; font-weight:bold; border-radius:4px; }"
                                "QPushButton:hover{ background:#66BB6A; }");
        mainLayout->addWidget(todayBtn);

        connect(prevMonthBtn,&QPushButton::clicked,[this]{ changeMonth(-1); });
        connect(nextMonthBtn,&QPushButton::clicked,[this]{ changeMonth(1); });
        connect(todayBtn,&QPushButton::clicked,[this]{ selectToday(); });

        QDate today = QDate::currentDate();
        gregorianToJalali(today.year(),today.month(),today.day(),jYear,jMonth,jDay);
        updateCalendar();
    }

signals:
    void dateSelected(int,int,int);

private:
    void selectDay(int d){ jDay=d; emit dateSelected(jYear,jMonth,jDay); close(); }
    void selectToday(){
        QDate today = QDate::currentDate();
        gregorianToJalali(today.year(),today.month(),today.day(),jYear,jMonth,jDay);
        updateCalendar();
        selectDay(jDay); // now works
    }
    void changeMonth(int delta){
        jMonth += delta;
        while(jMonth>12){ jMonth-=12; jYear++; }
        while(jMonth<1){ jMonth+=12; jYear--; }
        updateCalendar();
    }

    void updateCalendar(){
        QLayoutItem* item;
        while((item=gridLayout->takeAt(0))){ delete item->widget(); delete item; }

        QString weekdayBg = "#B3E5FC"; // bigger boxes background
        for(int i=0;i<7;i++){
            QLabel* lbl = new QLabel(weekDays[i]);
            lbl->setAlignment(Qt::AlignCenter);
            lbl->setFixedSize(44,32); // bigger boxes
            lbl->setStyleSheet(QString("color:#212121; font-weight:bold; font-size:10px; background:%1; border-radius:4px;").arg(weekdayBg));
            gridLayout->addWidget(lbl,0,i);
        }

        int days = jalaliMonthDays(jMonth,jYear);
        int firstWeekday = jalaliWeekday(jYear,jMonth,1);
        int row=1, col=firstWeekday;

        for(int d=1; d<=days; d++){
            QPushButton* btn = new QPushButton(toPersianNumber(d));
            btn->setFixedSize(36,36);
            QString style = "QPushButton { border:none; border-radius:6px; background:#F5F5F5; } QPushButton:hover{ background:#CFD8DC; }";
            if(col==6) style += " color:#E57373;"; // Friday red
            if(d==jDay) style += " background:#FFD54F;";
            btn->setStyleSheet(style);
            connect(btn,&QPushButton::clicked,[this,d]{ selectDay(d); });
            gridLayout->addWidget(btn,row,col);
            col++; if(col>6){ col=0; row++; }
        }

        monthLabel->setText(jalaliMonths[jMonth-1]+" "+toPersianNumber(jYear));
    }

    QString buttonStyle(){ return "QPushButton { border:none; border-radius:6px; background:#ECEFF1; font-size:12px; } QPushButton:hover { background:#CFD8DC; }"; }

    QPushButton *prevMonthBtn,*nextMonthBtn,*todayBtn;
    QLabel* monthLabel;
    QWidget* gridWidget;
    QGridLayout* gridLayout;
    int jYear,jMonth,jDay;
};

// --- Jalali Date Edit ---
class JalaliDateEdit : public QLineEdit{
    Q_OBJECT
public:
    JalaliDateEdit(QWidget* parent=nullptr):QLineEdit(parent){
        setReadOnly(true); setAlignment(Qt::AlignCenter);
        setStyleSheet("QLineEdit { font-size:14px; padding:4px; }");
        calendar = new JalaliCalendar(this);
        connect(calendar,&JalaliCalendar::dateSelected,[this](int y,int m,int d){
            setText(QString("%1/%2/%3").arg(toPersianNumber(y)).arg(toPersianNumber(m)).arg(toPersianNumber(d)));
        });
    }
protected:
    void mousePressEvent(QMouseEvent* event) override{
        QLineEdit::mousePressEvent(event);
        QRect screen = this->screen()->geometry();
        calendar->move(mapToGlobal(QPoint(0,height())));
        if(calendar->x()+calendar->width()>screen.right()) calendar->move(screen.right()-calendar->width(), calendar->y());
        calendar->exec();
    }
private:
    JalaliCalendar* calendar;
};

int main(int argc,char* argv[]){
    QApplication app(argc,argv);
    QWidget w; w.setLayout(new QVBoxLayout());
    JalaliDateEdit* edit=new JalaliDateEdit();
    w.layout()->addWidget(edit);
    w.resize(360,380);
    w.show();
    return app.exec();
}

#include "main.moc"
