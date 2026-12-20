package org.finalfade.bpop;

public final class TouchHintsTest {
    // English line counts in the AB2P lesson table, including six placeholders.
    static final int[] counts = {14,6,9,3,8,3,9,20,24,12,1,1,1,1,9,9,6,6,3,3,12,15,
                                 1,1,3,3,9,18,15,8,5,15,6,6,11,9,3,9,8,12,9,15,6};
    public static void main(String[] args) {
        int lessons=0,pages=0;
        for (int i=0;i<counts.length;i++) {
            int code=100*(i+1);
            if (counts[i]==1) { assert TouchHints.message(code).isEmpty(); continue; }
            lessons++;
            for (int start=0;start<counts[i];start+=3) {
                String msg=TouchHints.message(code+start/3);
                assert !msg.isEmpty() && msg.length()<=96 : msg;
                pages++;
            }
        }
        assert TouchHints.message(0).isEmpty();
        assert TouchHints.message(4400).isEmpty();
        assert TouchHints.message(201).contains("two fingers");
        assert TouchHints.message(400).contains("Swipe");
        assert TouchHints.message(600).contains("Inspect");
        assert TouchHints.message(700).contains("cycle ranges");
        assert TouchHints.message(701).contains("Swipe");
        assert TouchHints.message(907).contains("Give Orders");
        assert TouchHints.message(2000).contains("Next unit");
        assert TouchHints.message(2204).contains("X to cancel");
        assert TouchHints.message(2600).contains("facing arrow");
        assert TouchHints.message(2902).contains("missile range");
        assert TouchHints.message(4002).contains("Discard");
        System.out.println(lessons+" lessons and "+pages+" English tutorial pages covered.");
        if(args.length==1)for(int i=0;i<counts.length;i++)
            for(int j=0;j<counts[i];j+=3){
                int id=(i+1)*100+j/3;
                System.out.println(id+" "+TouchHints.message(id));
            }
    }
}
