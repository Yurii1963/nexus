/****************************************************************************
** Meta object code from reading C++ file 'Playback.h'
**
** Created by: The Qt Meta Object Compiler version 68 (Qt 6.4.2)
**
** WARNING! All changes made in this file will be lost!
*****************************************************************************/

#include <memory>
#include "../../../modules/animation/Playback.h"
#include <QtCore/qmetatype.h>
#if !defined(Q_MOC_OUTPUT_REVISION)
#error "The header file 'Playback.h' doesn't include <QObject>."
#elif Q_MOC_OUTPUT_REVISION != 68
#error "This file was generated using the moc from 6.4.2. It"
#error "cannot be used with the include files from this version of Qt."
#error "(The moc has changed too much.)"
#endif

#ifndef Q_CONSTINIT
#define Q_CONSTINIT
#endif

QT_BEGIN_MOC_NAMESPACE
QT_WARNING_PUSH
QT_WARNING_DISABLE_DEPRECATED
namespace {
struct qt_meta_stringdata_nexus__Playback_t {
    uint offsetsAndSizes[34];
    char stringdata0[16];
    char stringdata1[13];
    char stringdata2[1];
    char stringdata3[23];
    char stringdata4[2];
    char stringdata5[5];
    char stringdata6[6];
    char stringdata7[5];
    char stringdata8[11];
    char stringdata9[10];
    char stringdata10[14];
    char stringdata11[11];
    char stringdata12[10];
    char stringdata13[6];
    char stringdata14[8];
    char stringdata15[8];
    char stringdata16[7];
};
#define QT_MOC_LITERAL(ofs, len) \
    uint(sizeof(qt_meta_stringdata_nexus__Playback_t::offsetsAndSizes) + ofs), len 
Q_CONSTINIT static const qt_meta_stringdata_nexus__Playback_t qt_meta_stringdata_nexus__Playback = {
    {
        QT_MOC_LITERAL(0, 15),  // "nexus::Playback"
        QT_MOC_LITERAL(16, 12),  // "stateChanged"
        QT_MOC_LITERAL(29, 0),  // ""
        QT_MOC_LITERAL(30, 22),  // "nexus::Playback::State"
        QT_MOC_LITERAL(53, 1),  // "s"
        QT_MOC_LITERAL(55, 4),  // "play"
        QT_MOC_LITERAL(60, 5),  // "pause"
        QT_MOC_LITERAL(66, 4),  // "stop"
        QT_MOC_LITERAL(71, 10),  // "togglePlay"
        QT_MOC_LITERAL(82, 9),  // "nextFrame"
        QT_MOC_LITERAL(92, 13),  // "previousFrame"
        QT_MOC_LITERAL(106, 10),  // "firstFrame"
        QT_MOC_LITERAL(117, 9),  // "lastFrame"
        QT_MOC_LITERAL(127, 5),  // "State"
        QT_MOC_LITERAL(133, 7),  // "Stopped"
        QT_MOC_LITERAL(141, 7),  // "Playing"
        QT_MOC_LITERAL(149, 6)   // "Paused"
    },
    "nexus::Playback",
    "stateChanged",
    "",
    "nexus::Playback::State",
    "s",
    "play",
    "pause",
    "stop",
    "togglePlay",
    "nextFrame",
    "previousFrame",
    "firstFrame",
    "lastFrame",
    "State",
    "Stopped",
    "Playing",
    "Paused"
};
#undef QT_MOC_LITERAL
} // unnamed namespace

Q_CONSTINIT static const uint qt_meta_data_nexus__Playback[] = {

 // content:
      10,       // revision
       0,       // classname
       0,    0, // classinfo
       9,   14, // methods
       0,    0, // properties
       1,   79, // enums/sets
       0,    0, // constructors
       0,       // flags
       1,       // signalCount

 // signals: name, argc, parameters, tag, flags, initial metatype offsets
       1,    1,   68,    2, 0x06,    1 /* Public */,

 // slots: name, argc, parameters, tag, flags, initial metatype offsets
       5,    0,   71,    2, 0x0a,    3 /* Public */,
       6,    0,   72,    2, 0x0a,    4 /* Public */,
       7,    0,   73,    2, 0x0a,    5 /* Public */,
       8,    0,   74,    2, 0x0a,    6 /* Public */,
       9,    0,   75,    2, 0x0a,    7 /* Public */,
      10,    0,   76,    2, 0x0a,    8 /* Public */,
      11,    0,   77,    2, 0x0a,    9 /* Public */,
      12,    0,   78,    2, 0x0a,   10 /* Public */,

 // signals: parameters
    QMetaType::Void, 0x80000000 | 3,    4,

 // slots: parameters
    QMetaType::Void,
    QMetaType::Void,
    QMetaType::Void,
    QMetaType::Void,
    QMetaType::Void,
    QMetaType::Void,
    QMetaType::Void,
    QMetaType::Void,

 // enums: name, alias, flags, count, data
      13,   13, 0x2,    3,   84,

 // enum data: key, value
      14, uint(nexus::Playback::State::Stopped),
      15, uint(nexus::Playback::State::Playing),
      16, uint(nexus::Playback::State::Paused),

       0        // eod
};

Q_CONSTINIT const QMetaObject nexus::Playback::staticMetaObject = { {
    QMetaObject::SuperData::link<QObject::staticMetaObject>(),
    qt_meta_stringdata_nexus__Playback.offsetsAndSizes,
    qt_meta_data_nexus__Playback,
    qt_static_metacall,
    nullptr,
    qt_incomplete_metaTypeArray<qt_meta_stringdata_nexus__Playback_t,
        // Q_OBJECT / Q_GADGET
        QtPrivate::TypeAndForceComplete<Playback, std::true_type>,
        // method 'stateChanged'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        QtPrivate::TypeAndForceComplete<nexus::Playback::State, std::false_type>,
        // method 'play'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        // method 'pause'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        // method 'stop'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        // method 'togglePlay'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        // method 'nextFrame'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        // method 'previousFrame'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        // method 'firstFrame'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        // method 'lastFrame'
        QtPrivate::TypeAndForceComplete<void, std::false_type>
    >,
    nullptr
} };

void nexus::Playback::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    if (_c == QMetaObject::InvokeMetaMethod) {
        auto *_t = static_cast<Playback *>(_o);
        (void)_t;
        switch (_id) {
        case 0: _t->stateChanged((*reinterpret_cast< std::add_pointer_t<nexus::Playback::State>>(_a[1]))); break;
        case 1: _t->play(); break;
        case 2: _t->pause(); break;
        case 3: _t->stop(); break;
        case 4: _t->togglePlay(); break;
        case 5: _t->nextFrame(); break;
        case 6: _t->previousFrame(); break;
        case 7: _t->firstFrame(); break;
        case 8: _t->lastFrame(); break;
        default: ;
        }
    } else if (_c == QMetaObject::IndexOfMethod) {
        int *result = reinterpret_cast<int *>(_a[0]);
        {
            using _t = void (Playback::*)(nexus::Playback::State );
            if (_t _q_method = &Playback::stateChanged; *reinterpret_cast<_t *>(_a[1]) == _q_method) {
                *result = 0;
                return;
            }
        }
    }
}

const QMetaObject *nexus::Playback::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *nexus::Playback::qt_metacast(const char *_clname)
{
    if (!_clname) return nullptr;
    if (!strcmp(_clname, qt_meta_stringdata_nexus__Playback.stringdata0))
        return static_cast<void*>(this);
    return QObject::qt_metacast(_clname);
}

int nexus::Playback::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
{
    _id = QObject::qt_metacall(_c, _id, _a);
    if (_id < 0)
        return _id;
    if (_c == QMetaObject::InvokeMetaMethod) {
        if (_id < 9)
            qt_static_metacall(this, _c, _id, _a);
        _id -= 9;
    } else if (_c == QMetaObject::RegisterMethodArgumentMetaType) {
        if (_id < 9)
            *reinterpret_cast<QMetaType *>(_a[0]) = QMetaType();
        _id -= 9;
    }
    return _id;
}

// SIGNAL 0
void nexus::Playback::stateChanged(nexus::Playback::State _t1)
{
    void *_a[] = { nullptr, const_cast<void*>(reinterpret_cast<const void*>(std::addressof(_t1))) };
    QMetaObject::activate(this, &staticMetaObject, 0, _a);
}
QT_WARNING_POP
QT_END_MOC_NAMESPACE
