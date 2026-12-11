#pragma once
#include <iostream>
#include <typeinfo>

/* 进程级单例。
 *
 * 为什么这里仍然保留裸 new（而不是 make_unique / static T 对象）：
 *   1) 这些单例是 QWidget 派生（如 Coating），会挂进 Qt 对象树、被其它窗口引用；
 *   2) 静态析构顺序在 Qt 里不可靠——QApplication 析构后仍可能有人摸到单例，
 *      用 static T 或 static unique_ptr 都会在退出阶段踩到野对象；
 *   3) 交给操作系统回收（进程结束统一释放）是唯一不会出事的做法。
 *
 * C++11 起函数内静态变量的初始化由编译器加锁保证线程安全，
 * 所以原来那层 std::once_flag + call_once 是纯冗余，已去掉。
 */
template<typename T>
class Singleton
{
public:
    static T* instance()
    {
        static T* ins = new T();
        return ins;
    }

    Singleton() {}
    virtual ~Singleton()
    {
        std::cout << "~Singleton()" << typeid(T).name() << std::endl;
    }
protected:

private:
    Singleton(const Singleton&) = delete;
    Singleton& operator=(const Singleton&) = delete;
};
