#include <QApplication>
#include <QDialog>
#include <QLineEdit>
#include <QPushButton>
#include <QLabel>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QDate>
#include <QGraphicsDropShadowEffect>
#include <QPropertyAnimation>
#include <QEasingCurve>
#include <QMouseEvent>
#include <QScreen>

const QStringList jalaliMonths = {"فروردین","اردیبهشت","خرداد","تیر","مرداد","شهریور","مهر","آبان","آذر","دی","بهمن","اسفند"};
const QStringList weekDays = {"ش","ی","د","س","چ","پ","ج"};

QString toPersianNumber(int n){
    QString s = QString::number(n);
    for(int i=0;i<s.length();i++) s[i] = QChar(s[i].unicode() + 0x06F0 - '0');
    return s;
}

// Jalali <-> Gregorian conversions
void jalaliToGregorian(int jy,int jm,int jd,int &gy,int &gm,int &gd){
    int j_days_in_month[] = {31,31,31,31,31,31,30,30,30,30,30,29};
    int g_days_in_month[] = {31,28,31,30,31,30,31,31,30,31,30,31};
    jy -= 979;
    int days = 365*jy + jy/33*8 + (jy%33+3)/4;
    for(int i=0;i<jm-1;i++) days += j_days_in_month[i];
    days += jd-1;
    gy = 1600 + 400*(days/146097); days %=146097;
    bool leap=true;
    if(days >= 36525){ days--; gy+=100*(days/36524); days%=36524; if(days>=365) days++; else leap=false; }
    gy+=4*(days/1461); days%=1461;
    if(days>=366){ leap=false; days--; gy+=days/365; days%=365; }
    int i;
    for(i=0;i<12 && days>=g_days_in_month[i]+(i==1&&leap?1:0);i++) days-=g_days_in_month[i];
    gm=i+1; gd=days+1;
}

void gregorianToJalali(int gy,int gm,int gd,int &jy,int &jm,int &jd){
    int g_days_in_month[] = {31,28,31,30,31,30,31,31,30,31,30,31};
    int j_days_in_month[] = {31,31,31,31,31,31,30,30,30,30,30,29};
    int gy2=gy-1600, gm2=gm-1, gd2=gd-1;
    int g_day_no=365*gy2+(gy2+3)/4-(gy2+99)/100+(gy2+399)/400;
    for(int i=0;i<gm2;i++) g_day_no+=g_days_in_month[i];
    if(gm2>1 && ((gy%4==0 && gy%100!=0) || gy%400==0)) g_day_no++;
    g_day_no+=gd2;
    int j_day_no=g_day_no-79;
    int j_np=j_day_no/12053;
    j_day_no%=12053;
    jy=979+33*j_np+4*(j_day_no/1461);
    j_day_no%=1461;
    if(j_day_no>=366){ jy+=(j_day_no-1)/365; j_day_no=(j_day_no-1)%365; }
    for(jm=0;jm<11 && j_day_no>=j_days_in_month[jm];jm++) j_day_no-=j_days_in_month[jm];
    jd=j_day_no+1; jm++;
}

int jalaliMonthDays(int month,int year){
    if(month<=6) return 31;
    if(month<=11) return 30;
    return (year%33%4==1)?30:29;
}

class JalaliCalendar : public QDialog{
    Q_OBJECT
public:
    JalaliCalendar(QWidget* parent=nullptr):QDialog(parent){
        setWindowFlags(Qt::Popup | Qt::FramelessWindowHint);
        setLayoutDirection(Qt::RightToLeft);
        setAttribute(Qt::WA_TranslucentBackground);

        QVBoxLayout* outerLayout = new QVBoxLayout(this);
        outerLayout->setContentsMargins(0,0,0,0);

        QWidget* container = new QWidget(this);
        container->setObjectName("calendarContainer");
        container->setStyleSheet("#calendarContainer { background-color: #ffffff; border-radius:12px; }");
        container->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);

        QVBoxLayout* mainLayout = new QVBoxLayout(container);
        mainLayout->setContentsMargins(10,10,10,10);
        mainLayout->setSpacing(5);

        // Header
        QHBoxLayout* header = new QHBoxLayout();
        prevMonthBtn = new QPushButton("▶"); nextMonthBtn = new QPushButton("◀");
        monthLabel = new QLabel(container); monthLabel->setAlignment(Qt::AlignCenter);
        monthLabel->setStyleSheet(
            "font-weight:bold; font-size:16px; "
            "background: qlineargradient(x1:0,y1:0,x2:1,y2:0, stop:0 #FF8A65, stop:1 #FF7043);"
            "color:white; padding:6px; border-radius:8px;"
        );
        prevMonthBtn->setFixedSize(30,30); nextMonthBtn->setFixedSize(30,30);
        prevMonthBtn->setStyleSheet(buttonStyle()); nextMonthBtn->setStyleSheet(buttonStyle());
        header->addWidget(prevMonthBtn); header->addWidget(monthLabel); header->addWidget(nextMonthBtn);
        mainLayout->addLayout(header);

        // Grid container
        monthGridContainer = new QWidget(container);
        monthGridContainer->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);
        QVBoxLayout* containerLayout = new QVBoxLayout(monthGridContainer);
        containerLayout->setContentsMargins(0,0,0,0);
        monthGridWidget = new QWidget(monthGridContainer);
        containerLayout->addWidget(monthGridWidget);
        gridLayout = new QGridLayout(monthGridWidget); gridLayout->setSpacing(4);
        mainLayout->addWidget(monthGridContainer);

        // Today button
        todayBtn = new QPushButton("امروز");
        todayBtn->setStyleSheet(
            "QPushButton { background: qlineargradient(x1:0,y1:0,x2:1,y2:0, stop:0 #81C784, stop:1 #66BB6A);"
            "color:white; font-weight:bold; border-radius:6px; padding:6px; }"
            "QPushButton:hover { background: qlineargradient(x1:0,y1:0,x2:1,y2:0, stop:0 #66BB6A, stop:1 #43A047); }"
        );
        mainLayout->addWidget(todayBtn);

        outerLayout->addWidget(container);

        QDate today = QDate::currentDate();
        gregorianToJalali(today.year(),today.month(),today.day(),jYear,jMonth,jDay);

        connect(prevMonthBtn,&QPushButton::clicked,[this]{ changeMonth(-1); });
        connect(nextMonthBtn,&QPushButton::clicked,[this]{ changeMonth(1); });
        connect(todayBtn,&QPushButton::clicked,[this]{ selectToday(); });

        updateCalendar();

        // Shadow
        QGraphicsDropShadowEffect* shadow = new QGraphicsDropShadowEffect(this);
        shadow->setBlurRadius(25);
        shadow->setOffset(0,5);
        shadow->setColor(QColor(0,0,0,120));
        container->setGraphicsEffect(shadow);
    }

signals:
    void dateSelected(int year,int month,int day);

private:
    QString buttonStyle(){
        return "QPushButton { background:#fff; border-radius:15px; font-weight:bold; } QPushButton:hover{background:#FFE0B2;}";
    }

    void selectDay(int day){ jDay=day; emit dateSelected(jYear,jMonth,jDay); close(); }
    void selectToday(){
        QDate today=QDate::currentDate();
        gregorianToJalali(today.year(),today.month(),today.day(),jYear,jMonth,jDay);
        updateCalendar();
        emit dateSelected(jYear,jMonth,jDay);
        close();
    }

    void changeMonth(int delta){
        if(animating) return;
        animating=true;
        jMonth+=delta;
        if(jMonth<1){ jMonth=12; jYear--; }
        if(jMonth>12){ jMonth=1; jYear++; }
        updateCalendar();
        animating=false;
    }

    void updateCalendar(){
        if(gridLayout){
            QLayoutItem* item;
            while((item = gridLayout->takeAt(0)) != nullptr){ delete item->widget(); delete item; }
        }

        for(int i=0;i<7;i++){
            QLabel* lbl=new QLabel(weekDays[i], monthGridWidget);
            lbl->setAlignment(Qt::AlignCenter);
            lbl->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Preferred);
            lbl->setStyleSheet("font-weight:bold; color:" + QString(i>=5?"#E57373":"#616161") + "; padding:4px;");
            gridLayout->addWidget(lbl,0,i);
        }

        int days = jalaliMonthDays(jMonth,jYear);
        int gy,gm,gd; jalaliToGregorian(jYear,jMonth,1,gy,gm,gd); QDate first(gy,gm,gd);
        int startCol = first.dayOfWeek()%7; int row=1,col=startCol;

        QDate today = QDate::currentDate();
        int tJy,tJm,tJd; gregorianToJalali(today.year(),today.month(),today.day(),tJy,tJm,tJd);

        for(int d=1; d<=days; d++){
            QPushButton* btn = new QPushButton(toPersianNumber(d), monthGridWidget);
            btn->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);
            btn->setMinimumSize(30,30);
            QFont f = btn->font(); f.setPointSize(12); btn->setFont(f);

            QString style = "QPushButton { border-radius:20px; font-weight:bold; background:#fefefe; }"
                            "QPushButton:hover { background:qlineargradient(x1:0,y1:0,x2:1,y2:1, stop:0 #FFF3E0, stop:1 #FFE0B2); }";

            if(d==tJd && jMonth==tJm && jYear==tJy)
                style="background:#81C784; border-radius:20px; font-weight:bold; color:white;";

            if(d==jDay)
                style="background:qlineargradient(x1:0,y1:0,x2:1,y2:1, stop:0 #FFA726, stop:1 #FB8C00); border-radius:20px; font-weight:bold; color:white;";

            int dayOfWeek=(startCol+d-1)%7;
            if(dayOfWeek>=5 && !(d==jDay || (d==tJd && jMonth==tJm && jYear==tJy))) style+="color:#E57373;";

            btn->setStyleSheet(style);
            connect(btn,&QPushButton::clicked,[this,d](){ selectDay(d); });

            gridLayout->addWidget(btn,row,col);
            col++; if(col>=7){ col=0; row++; }
        }

        monthLabel->setText(jalaliMonths[jMonth-1] + " " + toPersianNumber(jYear));
    }

    QPushButton *prevMonthBtn,*nextMonthBtn,*todayBtn;
    QLabel* monthLabel;
    QWidget* monthGridContainer,*monthGridWidget;
    QGridLayout* gridLayout=nullptr;
    int jYear,jMonth,jDay;
    bool animating=false;
};

// Editable line for selecting date
class JalaliDateEdit : public QLineEdit{
    Q_OBJECT
public:
    JalaliDateEdit(QWidget* parent=nullptr):QLineEdit(parent){
        setReadOnly(true); setAlignment(Qt::AlignCenter);
        setStyleSheet("QLineEdit { font-size:16px; padding:6px; }");
    }

protected:
    void mousePressEvent(QMouseEvent* event) override {
        QLineEdit::mousePressEvent(event);
        JalaliCalendar* dlg = new JalaliCalendar(this);
        QRect screen = this->screen()->geometry();
        dlg->move(mapToGlobal(QPoint(0,height())));
        if(dlg->x()+dlg->width()>screen.right()) dlg->move(screen.right()-dlg->width(), dlg->y());
        dlg->show();
        connect(dlg,&JalaliCalendar::dateSelected,[this](int y,int m,int d){
            setText(QString("%1/%2/%3").arg(toPersianNumber(y)).arg(toPersianNumber(m)).arg(toPersianNumber(d)));
        });
    }
};

int main(int argc,char* argv[]){
    QApplication app(argc,argv);
    QWidget w; w.setLayout(new QVBoxLayout());
    JalaliDateEdit* edit=new JalaliDateEdit();
    w.layout()->addWidget(edit);
    w.resize(300,300); w.show();
    return app.exec();
}

#include "main.moc"
