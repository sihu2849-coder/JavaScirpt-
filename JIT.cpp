#include "llvm/ExecutionEngine/Orc/LLJIT.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/Module.h"
#include "llvm/Transforms/Scalar.h"
#include "llvm/Transforms/Utils.h"
#include "llvm/IR/LegacyPassManager.h"

using namespace llvm;
using namespace llvm::orc;

int main() {
    // 1. LLVM 콘텍스트 및 JIT 엔진 초기화
    InitializeNativeTarget();
    InitializeNativeTargetAsmPrinter();
    auto JIT = ExitOnErr(LLJITBuilder().create());
    
    auto Context = std::make_unique<LLVMContext>();
    auto Module = std::make_unique<Module>("MyJITModule", *Context);
    IRBuilder<> Builder(*Context);

    // [예시] 함수 정의 (예: int func(int x) { return x * 4; })
    // 실제로는 복잡한 루프나 수식이 들어있다고 가정합니다.
    FunctionType *FuncType = FunctionType::get(Builder.getInt32Ty(), {Builder.getInt32Ty()}, false);
    Function *Func = Function::Create(FuncType, Function::ExternalLinkage, "my_func", Module.get());
    BasicBlock *BB = BasicBlock::Create(*Context, "entry", Func);
    Builder.SetInsertPoint(BB);
    
    // 연산 코드 생성 (x * 4) -> 최적화러가 시프트 연산(x << 2)으로 바꿀 타겟
    Value *Arg = &*Func->arg_begin();
    Value *Result = Builder.CreateMul(Arg, Builder.getInt32(4));
    Builder.CreateRet(Result);

    // ==========================================
    // 🔥 2. 강력한 최적화 패스 매니저 설정 (-O3 수준)
    // ==========================================
    std::unique_ptr<legacy::FunctionPassManager> FPM = std::make_unique<legacy::FunctionPassManager>(Module.get());

    // 💡 주요 강력 최적화 기능들 추가
    FPM->add(createInstructionCombiningPass());  // 명령어 조합 및 단순화 (x*4 를 x<<2 로 변환 등)
    FPM->add(createReassociatePass());           // 연산 재배치로 최적화 유도
    FPM->add(createGVNPass());                   // 중복되는 연산 값 제거
    FPM->add(createCFGSimplificationPass());     // 불필요한 제어 흐름 및 죽은 코드 제거
    FPM->add(createLoopVectorizePass());         // 루프를 CPU 벡터 명령어로 병렬화 (매우 강력)
    
    FPM->doInitialization();

    // 함수에 최적화 적용!
    FPM->run(*Func); 

    // ==========================================
    // 3. JIT 모듈 등록 및 함수 포인터 꺼내서 실행
    // ==========================================
    ExitOnErr(JIT->addIRModule(ThreadSafeModule(std::move(Module), std::move(Context))));
    
    // 컴파일된 기계어 주소 가져오기
    auto Sym = ExitOnErr(JIT->lookup("my_func"));
    int (*CompiledFunc)(int) = Sym.toPtr<int(*)(int)>();

    // 실행 (상상 초월할 정도로 최적화된 기계어로 실행됨)
    int output = CompiledFunc(10); 
    return 0;
}
