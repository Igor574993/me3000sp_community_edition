// Ghidra pre-analysis script for Sofar ME3000SP ARM.bin (NXP LPC17xx, Cortex-M3, loaded at 0x18000).
// Adds RAM/peripheral memory blocks, forces Thumb mode, and creates functions from the vector table.
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.*;
import ghidra.program.model.data.*;
import ghidra.program.model.lang.Register;
import ghidra.program.model.listing.*;
import ghidra.program.model.mem.*;
import ghidra.program.model.symbol.*;
import java.math.BigInteger;

public class Me3kSetup extends GhidraScript {
    static final long BASE = 0x18000L;

    static final String[] VECTORS = {
        "__initial_sp", "Reset_Handler", "NMI_Handler", "HardFault_Handler",
        "MemManage_Handler", "BusFault_Handler", "UsageFault_Handler", "Vector_Checksum",
        "Reserved_8", "Reserved_9", "Reserved_10", "SVC_Handler",
        "DebugMon_Handler", "Reserved_13", "PendSV_Handler", "SysTick_Handler",
        "WDT_IRQHandler", "TIMER0_IRQHandler", "TIMER1_IRQHandler", "TIMER2_IRQHandler",
        "TIMER3_IRQHandler", "UART0_IRQHandler", "UART1_IRQHandler", "UART2_IRQHandler",
        "UART3_IRQHandler", "PWM1_IRQHandler", "I2C0_IRQHandler", "I2C1_IRQHandler",
        "I2C2_IRQHandler", "SPI_IRQHandler", "SSP0_IRQHandler", "SSP1_IRQHandler",
        "PLL0_IRQHandler", "RTC_IRQHandler", "EINT0_IRQHandler", "EINT1_IRQHandler",
        "EINT2_IRQHandler", "EINT3_IRQHandler", "ADC_IRQHandler", "BOD_IRQHandler",
        "USB_IRQHandler", "CAN_IRQHandler", "DMA_IRQHandler", "I2S_IRQHandler",
        "ENET_IRQHandler", "RIT_IRQHandler", "MCPWM_IRQHandler", "QEI_IRQHandler",
        "PLL1_IRQHandler", "USBActivity_IRQHandler", "CANActivity_IRQHandler"
    };

    void block(String name, long start, long len, boolean volatileIo) throws Exception {
        Memory mem = currentProgram.getMemory();
        Address a = toAddr(start);
        if (mem.getBlock(a) != null) return;
        MemoryBlock b = mem.createUninitializedBlock(name, a, len, false);
        b.setRead(true);
        b.setWrite(true);
        b.setExecute(false);
        b.setVolatile(volatileIo);
    }

    @Override
    public void run() throws Exception {
        Memory mem = currentProgram.getMemory();
        MemoryBlock flash = mem.getBlock(toAddr(BASE));
        if (flash == null) throw new Exception("No block at 0x18000 - check -loader-baseAddr");
        flash.setName("FLASH");
        flash.setWrite(false);
        flash.setExecute(true);

        block("SRAM", 0x10000000L, 0x8000, false);      // local SRAM (initial SP 0x10008000)
        block("AHBSRAM", 0x2007C000L, 0x8000, false);   // AHB SRAM bank 0+1
        block("GPIO", 0x2009C000L, 0x4000, true);
        block("APB0", 0x40000000L, 0x80000, true);
        block("APB1", 0x40080000L, 0x80000, true);
        block("AHBPERIPH", 0x50000000L, 0x200000, true);
        block("SCS", 0xE000E000L, 0x1000, true);       // NVIC/SysTick/SCB

        // Whole flash image is Thumb code.
        Register tmode = currentProgram.getProgramContext().getRegister("TMode");
        currentProgram.getProgramContext().setValue(tmode, flash.getStart(), flash.getEnd(), BigInteger.ONE);

        SymbolTable st = currentProgram.getSymbolTable();
        Listing listing = currentProgram.getListing();
        int made = 0;
        for (int i = 0; i < VECTORS.length; i++) {
            Address slot = toAddr(BASE + 4L * i);
            long v = mem.getInt(slot) & 0xFFFFFFFFL;
            listing.clearCodeUnits(slot, slot.add(3), false);
            createData(slot, i == 0 || i == 7 ? DWordDataType.dataType : PointerDataType.dataType);
            st.createLabel(slot, "vec_" + VECTORS[i], SourceType.USER_DEFINED);
            if (i == 0 || i == 7 || v == 0) continue;
            Address target = toAddr(v & ~1L);
            if (!flash.contains(target)) {
                println("vector " + VECTORS[i] + " points outside image: 0x" + Long.toHexString(v));
                continue;
            }
            Function f = getFunctionAt(target);
            if (f == null) {
                disassemble(target);
                f = createFunction(target, VECTORS[i]);
                if (f != null) made++;
            } else {
                st.createLabel(target, VECTORS[i], SourceType.USER_DEFINED);
            }
        }
        println("Me3kSetup: memory map added, " + made + " vector functions created");
    }
}
